#pragma once
#include "BridgeCore.h"
#include <windows.h>
#include <filesystem>
#include <limits>
#include <stdexcept>

namespace nativebridge {
struct Handle {HANDLE h=INVALID_HANDLE_VALUE;explicit Handle(HANDLE value=INVALID_HANDLE_VALUE):h(value){}~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;};
inline std::filesystem::path pathFromUtf8(std::string_view value){std::u8string bytes;bytes.reserve(value.size());for(unsigned char c:value)bytes+=static_cast<char8_t>(c);return std::filesystem::path(bytes);}
// Win32 path for file APIs: absolute paths get the \\?\ prefix so a deep X-Plane
// folder is not limited to MAX_PATH (260). Relative paths are passed unchanged.
inline std::wstring longPath(const std::filesystem::path& p){
 auto q=p;q.make_preferred();std::wstring s=q.wstring();
 if(!q.is_absolute()||s.rfind(L"\\\\?\\",0)==0||s.rfind(L"\\\\.\\",0)==0)return s;
 if(s.rfind(L"\\\\",0)==0)return L"\\\\?\\UNC\\"+s.substr(2);
 return L"\\\\?\\"+s;
}
// Data folder beside the plugin's win_x64 folder, normalized so stores accept it
// whatever separators or "."/".." segments X-Plane reports.
inline std::filesystem::path bridgeDataRoot(std::string_view pluginFileUtf8){
 auto plugin=pathFromUtf8(pluginFileUtf8);if(plugin.empty())throw std::runtime_error("PLUGIN_PATH_INVALID");
 if(!plugin.is_absolute())plugin=std::filesystem::absolute(plugin);
 auto root=(plugin.lexically_normal().parent_path().parent_path()/L"BridgeData").make_preferred();
 if(!root.is_absolute()||root.lexically_normal()!=root)throw std::runtime_error("PLUGIN_PATH_INVALID");return root;
}
inline bool portableDirectory(const std::filesystem::path& root,bool create){
 if(!root.is_absolute()||root.lexically_normal()!=root)return false;
 auto attrs=GetFileAttributesW(longPath(root).c_str());
 if(attrs==INVALID_FILE_ATTRIBUTES){if(!create)return false;if(!CreateDirectoryW(longPath(root).c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;attrs=GetFileAttributesW(longPath(root).c_str());}
 return attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY)&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline std::uint64_t checksum(const std::vector<unsigned char>& data){std::uint64_t value=14695981039346656037ULL;for(auto byte:data){value^=byte;value*=1099511628211ULL;}return value;}
struct Receipt {std::uint64_t id=0;std::string wire;std::string recipient,origin;size_t cursor=0;};
struct StoredState {std::uint64_t next=1,nextReceipt=1,receiveGaps=0;std::string armedCallsign;std::vector<Outbound> jobs;std::vector<Receipt> responses;};
struct Binary {
 std::vector<unsigned char> bytes;size_t at=0;
 void number(std::uint64_t n){for(unsigned i=0;i<8;++i)bytes.push_back(static_cast<unsigned char>(n>>(i*8)));}
 std::uint64_t number(){if(bytes.size()-at<8)throw std::runtime_error("TRUNCATED_STORE");std::uint64_t n=0;for(unsigned i=0;i<8;++i)n|=std::uint64_t(bytes[at++])<<(i*8);return n;}
 void text(const std::string& s){number(s.size());bytes.insert(bytes.end(),s.begin(),s.end());}
 std::string text(size_t limit){auto n=number();if(n>limit||n>bytes.size()-at)throw std::runtime_error("INVALID_STORE_LENGTH");std::string s(reinterpret_cast<char*>(bytes.data()+at),size_t(n));at+=size_t(n);return s;}
};
class DurableStore {
 std::filesystem::path root_;Handle lease_;StoredState state_;bool healthy_=false;std::string reason_="UNOPENED",operation_="NONE";
#ifdef BRIDGE_TESTING
 bool failCommit_=false;
#endif
 static constexpr size_t MaxBytes=24*1024*1024;
 static bool regular(const std::filesystem::path& p){auto a=GetFileAttributesW(longPath(p).c_str());return a==INVALID_FILE_ATTRIBUTES?GetLastError()==ERROR_FILE_NOT_FOUND:!(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));}
 bool save(const StoredState& s){
  try{
   if(!healthy_)return false;
#ifdef BRIDGE_TESTING
   if(failCommit_){failCommit_=false;throw std::runtime_error("INJECTED_COMMIT_FAILURE");}
#endif
   Binary b;b.text("NHB_STORE_4");b.number(s.next);b.number(s.nextReceipt);b.number(s.receiveGaps);b.text(s.armedCallsign);b.number(s.jobs.size());
   for(const auto& j:s.jobs){b.number(j.id);b.number(static_cast<unsigned>(j.delivery));b.text(j.from);b.text(j.to);b.text(j.type);b.text(j.packet);}
   b.number(s.responses.size());for(const auto& r:s.responses){b.number(r.id);b.text(r.wire);b.text(r.recipient);b.text(r.origin);b.number(r.cursor);}
   Binary envelope;envelope.text("NHB_PLAIN_1");envelope.number(b.bytes.size());envelope.number(checksum(b.bytes));envelope.bytes.insert(envelope.bytes.end(),b.bytes.begin(),b.bytes.end());
   const auto& encoded=envelope.bytes;
   auto temp=root_/L"store.next",target=root_/L"store.bin";
   if(!regular(temp)||!regular(target))throw std::runtime_error("STORE_FILE_UNSAFE");
   {Handle f(CreateFileW(longPath(temp).c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    DWORD written=0;if(f.h==INVALID_HANDLE_VALUE||!WriteFile(f.h,encoded.data(),DWORD(encoded.size()),&written,nullptr)||written!=encoded.size()||!FlushFileBuffers(f.h))throw std::runtime_error("STORE_FLUSH_FAILED");}
   if(!MoveFileExW(longPath(temp).c_str(),longPath(target).c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("STORE_REPLACE_FAILED");return true;
  }catch(const std::exception& e){healthy_=false;reason_=e.what();return false;}
 }
 bool commit(StoredState next){if(!save(next))return false;state_=std::move(next);return true;}
 void load(){
  auto path=root_/L"store.bin";if(!regular(path))throw std::runtime_error("STORE_FILE_UNSAFE");
  Handle f(CreateFileW(longPath(path).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(f.h==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_NOT_FOUND){if(!save(state_))throw std::runtime_error(reason_);return;}throw std::runtime_error("STORE_READ_FAILED");}
  LARGE_INTEGER size{};if(!GetFileSizeEx(f.h,&size)||size.QuadPart<=0||size.QuadPart>MaxBytes)throw std::runtime_error("STORE_SIZE_INVALID");
  Binary envelope;envelope.bytes.resize(size_t(size.QuadPart));DWORD read=0;
  if(!ReadFile(f.h,envelope.bytes.data(),DWORD(envelope.bytes.size()),&read,nullptr)||read!=envelope.bytes.size())throw std::runtime_error("STORE_READ_FAILED");
  if(envelope.text(32)!="NHB_PLAIN_1")throw std::runtime_error("STORE_FORMAT_UNSUPPORTED_PRESERVED");auto length=envelope.number();auto expected=envelope.number();
  if(length!=envelope.bytes.size()-envelope.at)throw std::runtime_error("STORE_LENGTH_INVALID");Binary b;b.bytes.assign(envelope.bytes.begin()+envelope.at,envelope.bytes.end());
  if(checksum(b.bytes)!=expected)throw std::runtime_error("STORE_CHECKSUM_FAILED");
  if(b.text(32)!="NHB_STORE_4")throw std::runtime_error("STORE_VERSION_INVALID");StoredState s;s.next=b.number();s.nextReceipt=b.number();s.receiveGaps=b.number();s.armedCallsign=b.text(24);if(!s.armedCallsign.empty()&&!token(s.armedCallsign))throw std::runtime_error("STORE_CONTEXT_INVALID");auto count=b.number();if(count>128||!s.next||!s.nextReceipt)throw std::runtime_error("STORE_COUNT_INVALID");
  std::uint64_t last=0;for(std::uint64_t n=0;n<count;++n){Outbound j;j.id=b.number();auto status=b.number();if(!j.id||j.id<=last||j.id>=s.next||status>unsigned(Delivery::Uncertain)||status==unsigned(Delivery::Accepted))throw std::runtime_error("STORE_JOB_INVALID");last=j.id;
   j.delivery=static_cast<Delivery>(status);j.from=b.text(24);j.to=b.text(24);j.type=b.text(24);j.packet=b.text(4096);Queue validation;
   if(j.type=="poll"){if(!token(j.from)||j.to!="SERVER"||!j.packet.empty())throw std::runtime_error("STORE_POLL_INVALID");if(j.delivery!=Delivery::Queued){++s.receiveGaps;continue;}}
   else if(!validation.enqueue(j.from,j.to,j.type,j.packet))throw std::runtime_error("STORE_PAYLOAD_INVALID");if(j.type=="ping"&&j.delivery!=Delivery::Queued)continue;if(j.delivery==Delivery::InFlight)j.delivery=Delivery::Uncertain;s.jobs.push_back(std::move(j));}
  count=b.number();last=0;if(count>256)throw std::runtime_error("STORE_INBOX_INVALID");for(std::uint64_t n=0;n<count;++n){auto id=b.number();auto response=b.text(65536);auto recipient=b.text(24),origin=b.text(12);auto cursor=b.number();auto parsed=parse(response);if(id<=last||id>=s.nextReceipt||!parsed.valid||!token(recipient)||(origin!="poll"&&origin!="response")||cursor>=parsed.messages.size())throw std::runtime_error("STORE_RESPONSE_INVALID");last=id;s.responses.push_back({id,std::move(response),std::move(recipient),std::move(origin),size_t(cursor)});}
  if(b.at!=b.bytes.size())throw std::runtime_error("STORE_TRAILING_DATA");state_=std::move(s);CloseHandle(f.h);f.h=INVALID_HANDLE_VALUE;if(!save(state_))throw std::runtime_error(reason_);
 }
public:
 explicit DurableStore(const std::filesystem::path& root):root_(root){
  try{if(!portableDirectory(root,true))throw std::runtime_error("WRITABLE_PORTABLE_DIRECTORY_REQUIRED");auto lock=root/L"owner.lock";if(!regular(lock))throw std::runtime_error("STORE_LOCK_UNSAFE");
   lease_.h=CreateFileW(longPath(lock).c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);if(lease_.h==INVALID_HANDLE_VALUE)throw std::runtime_error("STORE_ALREADY_OWNED_OR_LOCK_FAILED");healthy_=true;load();reason_="READY";
  }catch(const std::exception& e){healthy_=false;reason_=e.what();}
 }
 bool healthy()const{return healthy_;}const std::string& reason()const{return reason_;}const std::string& operation()const{return operation_;}const StoredState& state()const{return state_;}
 std::uint64_t enqueue(std::string from,std::string to,std::string type,std::string packet){
  if(!healthy_){operation_=reason_;return 0;}
  if(state_.jobs.size()>=128){operation_="OUTBOUND_QUEUE_FULL";return 0;}
  if(state_.next==std::numeric_limits<std::uint64_t>::max()){operation_="MESSAGE_ID_LIMIT_REACHED";return 0;}
  Queue validation;if(!validation.enqueue(from,to,type,packet)){operation_="INVALID_OUTBOUND_MESSAGE";return 0;}
  auto next=state_;auto id=next.next++;next.jobs.push_back({id,std::move(from),std::move(to),std::move(type),std::move(packet),Delivery::Queued});operation_="OUTBOUND_COMMITTED";return commit(std::move(next))?id:0;
 }
 std::optional<Outbound> eligible(std::string_view callsign={})const{
  if(!healthy_||state_.responses.size()>=256||state_.nextReceipt==std::numeric_limits<std::uint64_t>::max())return {};
  for(const auto& j:state_.jobs)if(j.delivery==Delivery::Queued&&j.type=="poll"&&(callsign.empty()||j.from==callsign))return j;
  for(size_t n=0;n<state_.jobs.size();++n){const auto& j=state_.jobs[n];if(j.delivery!=Delivery::Queued||(!callsign.empty()&&j.from!=callsign))continue;
   bool dependent=false;if(j.type=="cpdlc")for(size_t prior=0;prior<n;++prior){const auto& p=state_.jobs[prior];if(p.type=="cpdlc"&&p.from==j.from&&p.to==j.to)dependent=true;}
   if(!dependent)return j;
  }return {};
 }
 const char* heldReason()const{
  if(state_.responses.size()>=256)return "INBOX_FULL_ACKNOWLEDGMENT_REQUIRED";
  if(state_.nextReceipt==std::numeric_limits<std::uint64_t>::max())return "RECEIPT_ID_LIMIT_REACHED";
  for(const auto& j:state_.jobs)if(j.delivery==Delivery::Queued)return "CPDLC_DEPENDENCY_HELD";
  for(const auto& j:state_.jobs)if(j.delivery==Delivery::Uncertain)return "DELIVERY_UNCERTAIN_HELD";
  return "DEFINITE_NON_SUBMISSION_RETRY_REQUIRED";
 }
 bool begin(std::uint64_t id){auto next=state_;for(auto& j:next.jobs)if(j.id==id&&j.delivery==Delivery::Queued){j.delivery=Delivery::InFlight;return commit(std::move(next));}return false;}
 bool finish(std::uint64_t id,Delivery result,const std::string& response={}){
  if(result!=Delivery::Accepted&&result!=Delivery::NotSubmitted&&result!=Delivery::Uncertain)return false;
  auto next=state_;for(size_t i=0;i<next.jobs.size();++i)if(next.jobs[i].id==id&&next.jobs[i].delivery==Delivery::InFlight){
   if(result==Delivery::Accepted){auto parsed=parse(response);if(!parsed.valid||next.responses.size()>=256||next.nextReceipt==std::numeric_limits<std::uint64_t>::max())return false;if(!parsed.messages.empty())next.responses.push_back({next.nextReceipt++,response,next.jobs[i].from,next.jobs[i].type=="poll"?"poll":"response",0});if(next.jobs[i].type!="poll"&&next.jobs[i].type!="ping")next.armedCallsign=next.jobs[i].from;next.jobs.erase(next.jobs.begin()+i);}
   else if(next.jobs[i].type=="poll"||next.jobs[i].type=="ping"){if(next.jobs[i].type=="poll"&&result==Delivery::Uncertain)++next.receiveGaps;next.jobs.erase(next.jobs.begin()+i);}
   else next.jobs[i].delivery=result;return commit(std::move(next));}return false;
 }
 bool retryDefinite(std::uint64_t id){auto next=state_;for(auto& j:next.jobs)if(j.id==id&&j.delivery==Delivery::NotSubmitted){j.delivery=Delivery::Queued;return commit(std::move(next));}return false;}
 bool acknowledge(std::uint64_t receiptId){if(state_.responses.empty()||state_.responses.front().id!=receiptId)return false;auto next=state_;next.responses.erase(next.responses.begin());return commit(std::move(next));}
 bool advance(std::uint64_t receiptId,size_t cursor){auto next=state_;for(size_t i=0;i<next.responses.size();++i){auto& r=next.responses[i];if(r.id==receiptId&&r.cursor==cursor){if(++r.cursor==parse(r.wire).messages.size())next.responses.erase(next.responses.begin()+i);return commit(std::move(next));}}return false;}
 bool enqueuePoll(const std::string& callsign){
  if(!healthy_||state_.armedCallsign!=callsign||state_.responses.size()>=256||state_.next==std::numeric_limits<std::uint64_t>::max())return false;
  auto next=state_;std::erase_if(next.jobs,[&](const auto& j){return j.type=="poll"&&j.delivery==Delivery::Queued&&j.from!=callsign;});
  if(next.jobs.size()>=128)return false;for(const auto& j:next.jobs)if(j.type=="poll")return false;
  next.jobs.push_back({next.next++,callsign,"SERVER","poll","",Delivery::Queued});return commit(std::move(next));
 }
 bool holdRecovered(){auto next=state_;bool changed=false;std::erase_if(next.jobs,[&](const auto& j){if(j.delivery==Delivery::Queued&&(j.type=="poll"||j.type=="ping")){changed=true;return true;}return false;});for(auto& j:next.jobs)if(j.delivery==Delivery::Queued){j.delivery=Delivery::NotSubmitted;changed=true;}return !changed||commit(std::move(next));}
 bool archiveHeld(std::uint64_t id){
  if(!healthy_)return false;auto next=state_;for(size_t i=0;i<next.jobs.size();++i){auto& j=next.jobs[i];if(j.id!=id||(j.delivery!=Delivery::Uncertain&&j.delivery!=Delivery::NotSubmitted))continue;
   Binary record;record.text("NHB_ARCHIVE_1");record.number(j.id);record.number(unsigned(j.delivery));record.text(j.from);record.text(j.to);record.text(j.type);record.text(j.packet);
   auto history=root_/L"History";if(!portableDirectory(history,true))return false;auto file=history/(std::to_wstring(id)+L".nhb");if(!regular(file))return false;
   auto attr=GetFileAttributesW(longPath(file).c_str());
   if(attr==INVALID_FILE_ATTRIBUTES){Handle out(CreateFileW(longPath(file).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));DWORD written=0;if(out.h==INVALID_HANDLE_VALUE||!WriteFile(out.h,record.bytes.data(),DWORD(record.bytes.size()),&written,nullptr)||written!=record.bytes.size()||!FlushFileBuffers(out.h))return false;}
   else{Handle in(CreateFileW(longPath(file).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));LARGE_INTEGER size{};if(in.h==INVALID_HANDLE_VALUE||!GetFileSizeEx(in.h,&size)||size.QuadPart!=static_cast<LONGLONG>(record.bytes.size()))return false;std::vector<unsigned char> bytes(record.bytes.size());DWORD read=0;if(!ReadFile(in.h,bytes.data(),DWORD(bytes.size()),&read,nullptr)||read!=bytes.size()||bytes!=record.bytes)return false;}
   next.jobs.erase(next.jobs.begin()+i);return commit(std::move(next));
  }return false;
 }
#ifdef BRIDGE_TESTING
 void failNextCommit(){failCommit_=true;}
#endif
};
}
