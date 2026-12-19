#pragma once
#include "DurableStore.h"
#include "Provider.h"
#include <charconv>
#include <map>
#include <sstream>
namespace nativebridge {
struct Settings {
 bool on=false,showCode=true,chime=true,followAox=true; /* followAox: Service follows the ACARS network AOX publishes (AeroOpsX/acars/network_profile) */int chimeOutput=0,chimeVolume=100; /* output: 0 cockpit speaker, 1 headset, 2 both; volume percent 10-200 */std::string callsign,code;int left=100,top=650,width=640,height=430;
 Provider provider=Provider::Hoppie;std::string sayIntentionsCode; const std::string& activeCode()const{return provider==Provider::SayIntentions?sayIntentionsCode:code;} bool operator==(const Settings&)const=default;
};
inline bool validCredential(const std::string& s){return s.size()<=256&&std::all_of(s.begin(),s.end(),[](unsigned char c){return c>32&&c<127;});}
inline bool safeFile(const std::filesystem::path& file){auto a=GetFileAttributesW(longPath(file).c_str());return a==INVALID_FILE_ATTRIBUTES?GetLastError()==ERROR_FILE_NOT_FOUND:!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));}
inline bool atomicText(const std::filesystem::path& directory,const std::wstring& name,const std::string& content,bool replace=true){
 if(content.size()>65536||!portableDirectory(directory,true))return false;auto target=directory/name,temp=directory/(name+L".next");if(!safeFile(target)||!safeFile(temp))return false;
 {Handle file(CreateFileW(longPath(temp).c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));DWORD n=0;if(file.h==INVALID_HANDLE_VALUE||!WriteFile(file.h,content.data(),DWORD(content.size()),&n,nullptr)||n!=content.size()||!FlushFileBuffers(file.h))return false;}
 return MoveFileExW(longPath(temp).c_str(),longPath(target).c_str(),(replace?MOVEFILE_REPLACE_EXISTING:0)|MOVEFILE_WRITE_THROUGH)!=FALSE;
}
inline bool validSettings(const Settings& s){return validProvider(s.provider)&&s.chimeOutput>=0&&s.chimeOutput<=2&&s.chimeVolume>=10&&s.chimeVolume<=200&&(s.callsign.empty()||token(s.callsign))&&validCredential(s.sayIntentionsCode)&&validCredential(s.code)&&s.width>=480&&s.width<=1600&&s.height>=360&&s.height<=1200&&s.left>=-32768&&s.left<=32768&&s.top>=-32768&&s.top<=32768;}
inline bool saveSettings(const std::filesystem::path& root,const Settings& s){
 if(!validSettings(s))return false;
 const std::string text="NHB_SETTINGS_2\nprovider="+std::string(providerId(s.provider))+"\nsayintentions_code="+s.sayIntentionsCode+"\non="+std::to_string(s.on)+"\ncallsign="+s.callsign+"\ncode="+s.code+"\nshow_code="+std::to_string(s.showCode)+"\nleft="+std::to_string(s.left)+"\ntop="+std::to_string(s.top)+"\nwidth="+std::to_string(s.width)+"\nheight="+std::to_string(s.height)+"\n"+(s.chime?"":"chime=0\n")+(s.chimeOutput?"chime_output="+std::to_string(s.chimeOutput)+"\n":"")+(s.chimeVolume!=100?"chime_volume="+std::to_string(s.chimeVolume)+"\n":"")+(s.followAox?"":"follow_aox=0\n");
 return atomicText(root,L"BridgeSettings.ini",text);
}
struct SettingsLoad {bool ok=false;Settings settings;std::string reason;};
inline SettingsLoad loadSettings(const std::filesystem::path& root){
 if(!portableDirectory(root,true))return {false,{},"SETTINGS_DIRECTORY_UNWRITABLE"};auto file=root/L"BridgeSettings.ini";if(!safeFile(file))return {false,{},"SETTINGS_FILE_UNSAFE"};
 Handle handle(CreateFileW(longPath(file).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 if(handle.h==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_NOT_FOUND)return {true,{},"DEFAULTS"};return {false,{},"SETTINGS_READ_FAILED"};}
 LARGE_INTEGER size{};if(!GetFileSizeEx(handle.h,&size)||size.QuadPart<1||size.QuadPart>4096)return {false,{},"SETTINGS_SIZE_INVALID"};
 std::string text(size_t(size.QuadPart),'\0');DWORD n=0;if(!ReadFile(handle.h,text.data(),DWORD(text.size()),&n,nullptr)||n!=text.size())return {false,{},"SETTINGS_READ_FAILED"};
 if(text.find('\0')!=text.npos)return {false,{},"SETTINGS_FORMAT_INVALID"};
 std::istringstream input(text);std::string line;std::getline(input,line);if(!line.empty()&&line.back()=='\r')line.pop_back();const bool legacy=line=="NHB_SETTINGS_1";if(!legacy&&line!="NHB_SETTINGS_2")return {false,{},"SETTINGS_VERSION_UNSUPPORTED"};
 std::map<std::string,std::string> values;while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty())continue;auto at=line.find('=');if(at==line.npos||values.size()>=14||!values.emplace(line.substr(0,at),line.substr(at+1)).second)return {false,{},"SETTINGS_FORMAT_INVALID"};}
 const std::string keys[]={"on","callsign","code","show_code","left","top","width","height"};const bool chimeKey=!legacy&&values.contains("chime"),outputKey=!legacy&&values.contains("chime_output"),volumeKey=!legacy&&values.contains("chime_volume"),followKey=!legacy&&values.contains("follow_aox");if(values.size()!=(legacy?8u:10u+unsigned(chimeKey)+unsigned(outputKey)+unsigned(volumeKey)+unsigned(followKey)))return {false,{},"SETTINGS_FIELDS_INVALID"};for(auto& key:keys)if(!values.contains(key))return {false,{},"SETTINGS_FIELDS_INVALID"};
 Settings s;if(!legacy){if(!values.contains("provider")||!values.contains("sayintentions_code"))return {false,{},"SETTINGS_FIELDS_INVALID"};if(values.at("provider")=="sayintentions")s.provider=Provider::SayIntentions;else if(values.at("provider")!="hoppie")return {false,{},"SETTINGS_PROVIDER_INVALID"};s.sayIntentionsCode=values.at("sayintentions_code");}auto number=[&](const std::string& key,int& out){auto& value=values.at(key);auto r=std::from_chars(value.data(),value.data()+value.size(),out);return r.ec==std::errc{}&&r.ptr==value.data()+value.size();};int on=0,show=0;
 if(!number("on",on)||(on!=0&&on!=1)||!number("show_code",show)||(show!=0&&show!=1)||!number("left",s.left)||!number("top",s.top)||!number("width",s.width)||!number("height",s.height))return {false,{},"SETTINGS_VALUE_INVALID"};
 int chime=1;if(chimeKey&&(!number("chime",chime)||(chime!=0&&chime!=1)))return {false,{},"SETTINGS_VALUE_INVALID"};s.chime=chime!=0;int follow=1;if(followKey&&(!number("follow_aox",follow)||(follow!=0&&follow!=1)))return {false,{},"SETTINGS_VALUE_INVALID"};s.followAox=follow!=0;if(outputKey&&(!number("chime_output",s.chimeOutput)||s.chimeOutput<0||s.chimeOutput>2))return {false,{},"SETTINGS_VALUE_INVALID"};if(volumeKey&&(!number("chime_volume",s.chimeVolume)||s.chimeVolume<10||s.chimeVolume>200))return {false,{},"SETTINGS_VALUE_INVALID"};
 s.on=on!=0;s.showCode=show!=0;s.callsign=callsignToken(values.at("callsign"));s.code=values.at("code");if(!validSettings(s))return {false,{},"SETTINGS_VALUE_INVALID"};return {true,std::move(s),"LOADED"};
}
}
