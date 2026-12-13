#ifndef UCDU_CPDLC_ENVELOPE_INCLUDED
#define UCDU_CPDLC_ENVELOPE_INCLUDED
#pragma once
#include <string>
#include <optional>
#include <cstdint>
#include <charconv>
#include <algorithm>
namespace ucdu {
struct Cpdlc {std::uint64_t id=0;std::optional<std::uint64_t> reply;std::string response,text;};
inline std::optional<Cpdlc> parse_cpdlc(const std::string& wire){
 if(wire.size()>4096||wire.compare(0,7,"/data2/")!=0)return {};
 Cpdlc p;std::size_t at=7;std::string parts[3];
 for(auto& part:parts){auto end=wire.find('/',at);if(end==wire.npos)return {};part=wire.substr(at,end-at);at=end+1;}
 auto number=[](const std::string& s,std::uint64_t& n){if(s.empty()||s.size()>10)return false;auto r=std::from_chars(s.data(),s.data()+s.size(),n);return r.ec==std::errc{}&&r.ptr==s.data()+s.size()&&n<=2147483647;};
 if(!number(parts[0],p.id))return {};
 if(!parts[1].empty()){std::uint64_t n=0;if(!number(parts[1],n))return {};p.reply=n;}
 p.response=parts[2];if(p.response!="NE"&&p.response!="N"&&p.response!="Y"&&p.response!="WU"&&p.response!="AN"&&p.response!="R")return {};
 p.text=wire.substr(at);if(p.text.empty()||p.text.find_first_of("{}")!=p.text.npos||!std::all_of(p.text.begin(),p.text.end(),[](unsigned char c){return c>=32&&c<=126;}))return {};
 return p;
}
inline std::string cpdlc_text(const std::string& wire){auto p=parse_cpdlc(wire);if(!p)return "UNSUPPORTED CPDLC: "+wire;auto text=p->text;std::replace(text.begin(),text.end(),'@',' ');return text;}
inline bool cpdlc_reply_allowed(const Cpdlc& p,const std::string& text){
 if(p.response=="Y")return !text.empty()&&text.size()<=450&&text.find_first_of("{}") == text.npos&&std::all_of(text.begin(),text.end(),[](unsigned char c){return c>=32&&c<=126;});
 if(text=="STANDBY")return p.response=="WU"||p.response=="AN"||p.response=="R"||p.response=="Y";
 return (p.response=="WU"&&(text=="WILCO"||text=="UNABLE"))||(p.response=="AN"&&(text=="AFFIRM"||text=="NEGATIVE"))||(p.response=="R"&&text=="ROGER");
}
}

#endif

