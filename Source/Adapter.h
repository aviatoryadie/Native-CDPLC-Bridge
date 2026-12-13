#pragma once
#include "Worker.h"
#include <map>
namespace nativebridge {
inline std::string quote(const std::string& s){std::string out="\"";const char* hex="0123456789ABCDEF";for(unsigned char c:s){if(c=='"'||c=='\\'){out+='\\';out+=char(c);}else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}return out+'"';}
inline std::optional<std::map<std::string,std::string>> dictionary(std::string_view input){
 if(input.size()>16384)return {};size_t i=0;auto ws=[&]{while(i<input.size()&&(input[i]==' '||input[i]=='\r'||input[i]=='\n'||input[i]=='\t'))++i;};
 auto str=[&]() ->std::optional<std::string>{
  if(i==input.size()||(input[i]!='"'&&input[i]!='\''))return {};char delimiter=input[i++];std::string out;
  auto code=[&]() ->std::optional<unsigned>{if(input.size()-i<4)return {};unsigned value=0;for(unsigned n=0;n<4;++n){unsigned char c=input[i++];unsigned digit=c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:99;if(digit>15)return {};value=value*16+digit;}return value;};
  while(i<input.size()){unsigned char c=input[i++];if(c==delimiter)return out;if(c<32)return {};if(c!='\\'){out+=char(c);continue;}if(i==input.size())return {};c=input[i++];
   switch(c){case '\\':case '/':case '"':out+=char(c);break;case '\'':if(delimiter!='\'')return {};out+='\'';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;case 'b':out+='\b';break;case 'f':out+='\f';break;
    case 'u':{auto value=code();if(!value)return {};unsigned v=*value;
     if(v>=0xD800&&v<=0xDBFF){if(input.size()-i<2||input[i++]!='\\'||input[i++]!='u')return {};auto low=code();if(!low||*low<0xDC00||*low>0xDFFF)return {};v=0x10000+((v-0xD800)<<10)+*low-0xDC00;}
     else if(v>=0xDC00&&v<=0xDFFF)return {};
     if(v<128)out+=char(v);else if(v<2048){out+=char(0xC0|(v>>6));out+=char(0x80|(v&63));}else if(v<65536){out+=char(0xE0|(v>>12));out+=char(0x80|((v>>6)&63));out+=char(0x80|(v&63));}else{out+=char(0xF0|(v>>18));out+=char(0x80|((v>>12)&63));out+=char(0x80|((v>>6)&63));out+=char(0x80|(v&63));}break;}
    default:return {};
   }
  }return {};
 };
 ws();if(i==input.size()||input[i++]!='{')return {};ws();std::map<std::string,std::string> out;
 if(i<input.size()&&input[i]=='}'){++i;ws();return i==input.size()?std::optional(out):std::nullopt;}
 while(i<input.size()){auto key=str();ws();if(!key||i==input.size()||input[i++]!=':')return {};ws();auto value=str();if(!value||out.contains(*key)||out.size()>=8)return {};out.emplace(*key,*value);ws();if(i==input.size())return {};char end=input[i++];if(end=='}'){ws();return i==input.size()?std::optional(out):std::nullopt;}if(end!=',')return {};ws();}return {};
}
struct AdapterFields {
 std::string legacy,to,type,packet,sendCallsign,callsign,origin,from,inType,inPacket,inbox;
 int clear=0,fast=0,ready=0;std::uint64_t generation=0,arrivals=0;
 std::string outboundContext;
};
class Adapter {
 std::optional<std::future<std::uint64_t>> send_,advance_;std::uint64_t sentGeneration_=0,receipt_=0,observedGeneration_=0;size_t cursor_=0;
 std::string active_;bool linked_=false,lastFast_=false;std::string reason_="STOPPED";
 static bool done(std::future<std::uint64_t>& f){return f.wait_for(std::chrono::milliseconds(0))==std::future_status::ready;}
 void clearInbox(AdapterFields& f){f.origin.clear();f.from.clear();f.inType.clear();f.inPacket.clear();f.inbox.clear();f.clear=0;receipt_=0;cursor_=0;}
public:
 const std::string& reason()const{return reason_;}
 void start(const std::string& callsign){active_=callsign;linked_=false;lastFast_=false;reason_="STARTING";}
 void stop(AdapterFields& f){
  if(send_&&done(*send_)){auto id=send_->get();if(id&&f.generation==sentGeneration_){f.legacy.clear();f.to.clear();f.type.clear();f.packet.clear();}}
  active_.clear();linked_=false;f.ready=0;f.callsign.clear();send_.reset();advance_.reset();clearInbox(f);reason_="STOPPED";
 }
 void pump(Worker& worker,AdapterFields& f){
  auto status=worker.status();if(!status.ready){f.ready=0;reason_=status.reason;return;}f.callsign=active_;
  // A successful user link-test or accepted outbound establishes transport readiness.
  linked_=status.linked;f.ready=linked_;reason_=status.reason;
  if(!f.sendCallsign.empty()){if(f.sendCallsign!=active_){f.ready=0;worker.requestStop();reason_="STOP_TO_CHANGE_CALLSIGN";return;}else f.sendCallsign.clear();}
  if(f.fast&&!lastFast_){auto request=worker.requestFastPoll();(void)request;}lastFast_=f.fast!=0;
  if(send_&&done(*send_)){auto id=send_->get();send_.reset();if(id){if(f.generation==sentGeneration_){f.legacy.clear();f.to.clear();f.type.clear();f.packet.clear();}}else reason_="OUTBOUND_NOT_QUEUED_CHECK_STATUS";}
  if(advance_&&done(*advance_)){auto ok=advance_->get();advance_.reset();if(ok)clearInbox(f);else{f.clear=0;reason_="RECEIPT_ACKNOWLEDGMENT_FAILED";}}
  if(f.clear&&receipt_&&!advance_){advance_=worker.advance(receipt_,cursor_);}
  if(!receipt_&&!advance_){auto receipt=worker.inbox();if(receipt){auto parsed=parse(receipt->wire);if(parsed.valid&&receipt->cursor<parsed.messages.size()){
    const auto& m=parsed.messages[receipt->cursor];receipt_=receipt->id;cursor_=receipt->cursor;f.clear=0;f.origin=receipt->origin;f.from=m.from;f.inType=m.type;f.inPacket=m.packet;
    ++f.arrivals;f.inbox="{"+quote(f.origin)+":"+quote("{"+m.from+" "+m.type+" {"+m.packet+"}}")+"}";
   }}}
  if(send_)return;if(observedGeneration_!=f.generation){observedGeneration_=f.generation;return;}
  if(!f.outboundContext.empty()&&f.outboundContext!=active_){reason_="DRAFT_CALLSIGN_MISMATCH_HELD";return;}
  Outbound request;request.from=active_;
  if(!f.to.empty()&&!f.type.empty()&&!f.packet.empty()){request.to=f.to;request.type=f.type;request.packet=f.packet;}
  else if(!f.legacy.empty()){
   auto parsed=dictionary(f.legacy);if(!parsed){reason_="INVALID_LEGACY_MESSAGE";return;}
   for(const auto& key:{"to","type","packet"})if(!parsed->contains(key)){reason_="INCOMPLETE_LEGACY_MESSAGE";return;}
   if(parsed->contains("from")&&callsignToken(parsed->at("from"))!=active_){reason_="MESSAGE_CALLSIGN_MISMATCH";return;}
   request.to=parsed->at("to");request.type=parsed->at("type");request.packet=parsed->at("packet");
  }else return;
  request.to=callsignToken(request.to);request.type=typeToken(request.type);Queue validation;if(!validation.enqueue(request.from,request.to,request.type,request.packet)){reason_="INVALID_OUTBOUND_MESSAGE";return;}
  sentGeneration_=f.generation;send_=worker.send(std::move(request));
 }
};
}
