#pragma once
#include "Settings.h"
#include "Worker.h"
#include <functional>
#include <fstream>
#include "UniversalCduContract.h"
#include "UniversalCduCpdlc.h"
#include <cstring>
#include <map>
#include <objbase.h>
#include <wincrypt.h>
namespace nativebridge {
// Independent opt-in client lease. Never shares drafts/acknowledgements with
// the legacy adapter. Controller must be OFF before a lease can be acquired.
class ClientSession {
 int owner_=-1;std::uint64_t session_=0;std::string callsign_,scope_;
 std::unique_ptr<Worker> worker_;Time last_{};
 struct Submission {std::string to,type,body;std::optional<std::future<std::uint64_t>> future;ucdu_bridge::Code code=ucdu_bridge::Pending;};
 std::map<std::uint64_t,Submission> submissions_;
 std::optional<std::future<std::uint64_t>> ack_;
 std::uint64_t ackId_=0,ackCursor_=0;
 template<size_t N> static bool valid(const char(&s)[N]) {return std::memchr(s,0,N)!=nullptr;}
 template<size_t N> static void text(char(&out)[N],const std::string& s){std::memset(out,0,N);std::memcpy(out,s.data(),std::min(N-1,s.size()));}
 static std::filesystem::path accountRoot(const std::filesystem::path& root,const std::string& credential,const std::string& callsign){
  HCRYPTPROV provider=0;HCRYPTHASH hash=0;
  if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))throw std::runtime_error("ACCOUNT_NAMESPACE_FAILED");
  bool ok=CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)!=0;
  if(ok)ok=CryptHashData(hash,reinterpret_cast<const BYTE*>(credential.data()),static_cast<DWORD>(credential.size()),0)!=0;
  BYTE bytes[32]{};DWORD count=32;if(ok)ok=CryptGetHashParam(hash,HP_HASHVAL,bytes,&count,0)!=0;
  if(hash)CryptDestroyHash(hash);CryptReleaseContext(provider,0);if(!ok)throw std::runtime_error("ACCOUNT_NAMESPACE_FAILED");
  std::string id;for(auto b:bytes){id+="0123456789abcdef"[b>>4];id+="0123456789abcdef"[b&15];}
  // This local account namespace is never published in logs or the client ABI.
  // Only bridge-owned folders (BridgeData and below) are created and must not be links;
  // folders above it belong to the user's X-Plane install and may be junctions.
  auto account=root/id/callsign; for(const auto& part:{root.parent_path(),root,root/id,account}){if(!portableDirectory(part,true))throw std::runtime_error("ACCOUNT_DIRECTORY_UNSAFE");} return account;
 }
 static std::string scope(const std::filesystem::path& root) {
  auto file=root/L"ClientScope.txt";
  if(!safeFile(file))throw std::runtime_error("CLIENT_SCOPE_UNSAFE");if(GetFileAttributesW(longPath(file).c_str())!=INVALID_FILE_ATTRIBUTES){Handle in(CreateFileW(longPath(file).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));std::string s(37,0);DWORD n=0;if(in.h==INVALID_HANDLE_VALUE||!ReadFile(in.h,s.data(),37,&n,nullptr))throw std::runtime_error("CLIENT_SCOPE_READ_FAILED");s.resize(n);if(s.size()!=36)throw std::runtime_error("CLIENT_SCOPE_INVALID");return s;}
  GUID id{};if(FAILED(CoCreateGuid(&id)))throw std::runtime_error("CLIENT_SCOPE_FAILED");
  char s[37]{};sprintf_s(s,"%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",id.Data1,id.Data2,id.Data3,id.Data4[0],id.Data4[1],id.Data4[2],id.Data4[3],id.Data4[4],id.Data4[5],id.Data4[6],id.Data4[7]);
  if(!atomicText(root,L"ClientScope.txt",s,false))throw std::runtime_error("CLIENT_SCOPE_SAVE_FAILED");return s;
 }
public:
 WorkerStatus status(){return worker_?worker_->status():WorkerStatus{};}
 bool owned()const{return owner_>=0;}bool active()const{return worker_!=nullptr;}
 void stop(){owner_=-1;callsign_.clear();scope_.clear();if(worker_)worker_->requestStop();}
 void shutdown(){stop();worker_.reset();submissions_.clear();ack_.reset();}
 void tick(){
  if(owned()&&std::chrono::steady_clock::now()-last_>std::chrono::seconds(10))stop();
  if(worker_&&worker_->finished()){worker_.reset();owner_=-1;submissions_.clear();ack_.reset();}
 }
 void handle(int caller,ucdu_bridge::Request& r,bool available,const std::filesystem::path& root,
   const std::function<std::unique_ptr<Transport>(const std::string&)>& factory){
  using namespace ucdu_bridge;
  if(r.bytes!=sizeof(Request)||r.abi!=version)return;
  r.code=Invalid;
  if(r.operation==Probe){r.code=Ok;text(r.reason,"Client lease ABI 1; telex/CPDLC send/receive");return;}
  if(!valid(r.callsign)||!valid(r.credential)||!valid(r.to)||!valid(r.type)||!valid(r.body)||!valid(r.scope))return;
  tick();
  if(r.operation==Acquire){
   if(!available||active()){r.code=Busy;text(r.reason,"Turn bridge OFF; wait for existing session to stop");return;}
   if(!token(r.callsign)||std::string(r.callsign)=="SERVER"||!validCredential(r.credential)||!r.credential[0])return;
   // Scope identifies the durable journal, not a credential or session token.
   try{auto account=accountRoot(root,r.credential,r.callsign);scope_=scope(account)+":"+r.callsign;callsign_=r.callsign;
    worker_=std::make_unique<Worker>(account,factory(r.credential),std::chrono::seconds(5),callsign_,true,true,true);
    GUID nonce{};if(FAILED(CoCreateGuid(&nonce)))throw std::runtime_error("SESSION_NONCE_FAILED");std::memcpy(&session_,&nonce,8);if(!session_)session_=1;owner_=caller;last_=std::chrono::steady_clock::now();submissions_.clear();ack_.reset();r.session=session_;r.code=Ok;
   }catch(const std::exception& e){stop();r.code=Rejected;text(r.reason,std::string("Client journal/transport initialization failed: ")+e.what());}catch(...){stop();r.code=Rejected;text(r.reason,"Client journal/transport initialization failed");}return;
  }
  if(caller!=owner_||r.session!=session_||!worker_){r.code=Disconnected;return;}
  const std::string suppliedScope=r.scope;last_=std::chrono::steady_clock::now();text(r.callsign,callsign_);text(r.scope,scope_);
  if(r.operation==Release){stop();r.code=Ok;return;}
  auto status=worker_->status();
  if(r.operation==Status){r.code=status.linked?Ok:Pending;text(r.reason,status.reason);return;}
  if(r.operation==Capabilities){r.request_id=capability_telex|capability_cpdlc;r.code=Ok;return;}
  if(r.operation==Peek||r.operation==Ack){
   auto receipt=worker_->inbox();
   if(r.operation==Ack){
    if(suppliedScope!=scope_){r.code=Invalid;return;}
    if(ack_&&(ackId_!=r.receipt_id||ackCursor_!=r.cursor)){r.code=Invalid;return;}
    if(ack_){if(ack_->wait_for(std::chrono::seconds(0))!=std::future_status::ready){r.code=Pending;return;}auto ok=ack_->get();ack_.reset();r.code=ok?Ok:Rejected;return;}
    if(!receipt||r.receipt_id!=receipt->id||r.cursor!=receipt->cursor){r.code=Invalid;return;}
    ackId_=r.receipt_id;ackCursor_=r.cursor;ack_=worker_->advance(ackId_,static_cast<size_t>(ackCursor_));r.code=Pending;return;
   }
   if(ack_){r.code=Pending;return;}
   if(!receipt){r.code=Pending;return;}
   auto parsed=parse(receipt->wire);if(!parsed.valid||receipt->cursor>=parsed.messages.size()){r.code=Rejected;return;}
   const auto&m=parsed.messages[receipt->cursor];if(m.packet.size()>4096||m.from.size()>8||(m.type!="telex"&&m.type!="cpdlc")){r.code=Rejected;return;}
   r.receipt_id=receipt->id;r.cursor=receipt->cursor;text(r.from,m.from);text(r.type,m.type);text(r.body,m.packet);r.code=Ok;return;
  }
  if(r.operation==Send||r.operation==Result){
   if(!r.request_id)return;auto it=submissions_.find(r.request_id);
   if(it==submissions_.end()){
    if(r.operation!=Send){r.code=ucdu_bridge::Unknown;return;}
    if(submissions_.size()>=256){r.code=Busy;return;}
    if((std::string(r.type)!="telex"&&std::string(r.type)!="cpdlc")||!token(r.to)||std::string(r.to)=="SERVER"||std::string(r.to)==callsign_)return;
    const std::string body=r.body;
    if(body.empty()||body.size()>512||body.find_first_of("{}")!=body.npos||!std::all_of(body.begin(),body.end(),[](unsigned char c){return (c>=32&&c<=126)||c=='\r'||c=='\n';}))return;
    if(std::string(r.type)=="cpdlc"&&!ucdu::parse_cpdlc(body))return;
    Queue validator;if(!validator.enqueue(callsign_,r.to,r.type,r.body))return;
    Outbound job;job.from=callsign_;job.to=r.to;job.type=r.type;job.packet=r.body;
    Submission s;s.to=r.to;s.type=r.type;s.body=r.body;s.future=worker_->send(std::move(job));it=submissions_.emplace(r.request_id,std::move(s)).first;
   }else if(r.operation==Send&&(it->second.to!=r.to||it->second.type!=r.type||it->second.body!=r.body)){r.code=Invalid;return;}
   auto& s=it->second;if(s.future&&s.future->wait_for(std::chrono::seconds(0))==std::future_status::ready){s.code=s.future->get()?Accepted:Rejected;s.future.reset();}r.code=s.code;return;
  }
 }
};
}



