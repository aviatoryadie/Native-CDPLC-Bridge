#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nativebridge {
inline constexpr char Version[]="0.2.15";
inline std::string trim(std::string value){auto first=value.find_first_not_of(" \t\r\n"),last=value.find_last_not_of(" \t\r\n");return first==value.npos?"":value.substr(first,last-first+1);}
inline std::string callsignToken(std::string value){value=trim(std::move(value));for(auto& c:value)if(c>='a'&&c<='z')c=char(c-'a'+'A');return value;}
inline std::string typeToken(std::string value){value=trim(std::move(value));for(auto& c:value)if(c>='A'&&c<='Z')c=char(c-'A'+'a');return value;}
struct Message {std::string from,type,packet;};
struct Response {bool valid=false;bool accepted=false;std::vector<Message> messages;};
inline bool token(std::string_view s){
 return !s.empty()&&s.size()<=24&&std::all_of(s.begin(),s.end(),[](unsigned char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';});
}
// Full-consumption brace parser: keeps nested packet text and multiple messages.
// No regular expression that silently accepts only the first message.
inline Response parse(std::string_view text){
 Response r;if(text.size()>65536||text.find('\0')!=std::string_view::npos)return r;
 size_t i=0;auto ws=[&]{while(i<text.size()&&(text[i]==' '||text[i]=='\r'||text[i]=='\n'||text[i]=='\t'))++i;};
 ws();if(text.substr(i,2)!="ok")return r;i+=2;
 if(i<text.size()&&text[i]!=' '&&text[i]!='\r'&&text[i]!='\n'&&text[i]!='\t')return r;
 ws();while(i<text.size()){
  if(r.messages.size()==256||text[i++]!='{')return {};
  ws();auto word=[&](){size_t b=i;while(i<text.size()&&text[i]!=' '&&text[i]!='\t'&&text[i]!='\r'&&text[i]!='\n'&&text[i]!='{'&&text[i]!='}')++i;return std::string(text.substr(b,i-b));};
  auto from=word();ws();auto type=word();ws();if(!token(from)||!token(type)||i==text.size()||text[i++]!='{')return {};
  const size_t b=i;unsigned depth=1;while(i<text.size()&&depth){if(text[i]=='{')++depth;else if(text[i]=='}')--depth;if(depth>32)return {};if(depth)++i;}
  if(depth)return {};std::string packet(text.substr(b,i-b));++i;ws();if(i==text.size()||text[i++]!='}')return {};
  r.messages.push_back({std::move(from),std::move(type),std::move(packet)});ws();
 }
 r.valid=r.accepted=true;return r;
}
inline std::string formEncode(std::string_view s){
 static constexpr char hex[]="0123456789ABCDEF";std::string out;
 for(unsigned char c:s){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);
 else{out+='%';out+=hex[c>>4];out+=hex[c&15];}}return out;
}
enum class Delivery {Queued,InFlight,Accepted,NotSubmitted,Uncertain};
struct Outbound {std::uint64_t id=0;std::string from,to,type,packet;Delivery delivery=Delivery::Queued;};
// Transport-independent core. A future durable store must commit before dispatch.
// This milestone deliberately has no method that dispatches a live request.
class Queue {
 std::deque<Outbound> entries_;std::uint64_t next_=1;
public:
 static constexpr size_t Capacity=128;
 bool enqueue(std::string from,std::string to,std::string type,std::string packet){
  if(entries_.size()>=Capacity||!token(from)||!token(to)||packet.empty()||packet.size()>4096||packet.find('\0')!=std::string::npos)return false;
  static constexpr std::string_view types[]={"progress","cpdlc","telex","ping","posreq","position","datareq","inforeq"};
  if(std::find(std::begin(types),std::end(types),type)==std::end(types))return false;
  entries_.push_back({next_++,std::move(from),std::move(to),std::move(type),std::move(packet),Delivery::Queued});return true;
 }
 size_t size()const{return entries_.size();}
 const Outbound* front()const{return entries_.empty()?nullptr:&entries_.front();}
 bool begin(std::uint64_t id){if(entries_.empty()||entries_.front().id!=id||entries_.front().delivery!=Delivery::Queued)return false;entries_.front().delivery=Delivery::InFlight;return true;}
 bool finish(std::uint64_t id,Delivery result){
  if(entries_.empty()||entries_.front().id!=id||entries_.front().delivery!=Delivery::InFlight)return false;
  if(result!=Delivery::Accepted&&result!=Delivery::NotSubmitted&&result!=Delivery::Uncertain)return false;
  entries_.front().delivery=result;if(result==Delivery::Accepted)entries_.pop_front();return true;
 }
 // Only definite non-submission can be retried automatically. Uncertainty stays held.
 bool retryDefinite(){if(entries_.empty()||entries_.front().delivery!=Delivery::NotSubmitted)return false;entries_.front().delivery=Delivery::Queued;return true;}
};
using Time=std::chrono::steady_clock::time_point;
class PollSchedule {
 bool started_=false;Time next_{};
public:
 void firstOutboundAccepted(Time now){if(!started_){started_=true;next_=now+std::chrono::seconds(20);}}
 bool due(Time now)const{return started_&&now>=next_;}
 void expedite(Time now){if(started_)next_=std::min(next_,now+std::chrono::seconds(20));}
 void completed(Time now,unsigned randomValue){next_=now+std::chrono::seconds(45+randomValue%31);}
};
}

