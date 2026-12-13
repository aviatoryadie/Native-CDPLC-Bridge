#include "../Source/HttpsTransport.h"
#include <iostream>
#include <cstring>
using namespace nativebridge;
struct FakeHttp {
 enum Mode{Good,OpenFail,ConnectFail,RequestFail,OptionFail,SendFail,ReceiveFail,StatusFail,Malformed,TooLarge,ReadFail,Slow,Throw};
 static inline Mode mode=Good;static inline std::atomic_bool cancelled=false;static inline std::atomic<unsigned> closes=0,calls=0;static inline size_t offset=0;static inline std::string body;static inline std::wstring expectedHost=L"www.hoppie.nl";
 static constexpr auto deadline=std::chrono::milliseconds(50);
 static void reset(Mode m){mode=m;cancelled=false;closes=0;calls=0;offset=0;body.clear();}
 static HINTERNET Open(LPCWSTR,DWORD,LPCWSTR,LPCWSTR,DWORD){++calls;return mode==OpenFail?nullptr:reinterpret_cast<HINTERNET>(1);}
 static BOOL SetTimeouts(HINTERNET,int a,int b,int c,int d){return a==15000&&b==15000&&c==15000&&d==15000;}
 static HINTERNET Connect(HINTERNET,LPCWSTR host,INTERNET_PORT port,DWORD){if(std::wstring(host)!=expectedHost||port!=443)return nullptr;return mode==ConnectFail?nullptr:reinterpret_cast<HINTERNET>(2);}
 static HINTERNET OpenRequest(HINTERNET,LPCWSTR method,LPCWSTR path,LPCWSTR,LPCWSTR,LPCWSTR*,DWORD flags){if(std::wstring(method)!=L"POST"||std::wstring(path)!=L"/acars/system/connect.html"||!(flags&WINHTTP_FLAG_SECURE))return nullptr;return mode==RequestFail?nullptr:reinterpret_cast<HINTERNET>(3);}
 static BOOL SetOption(HINTERNET,DWORD key,LPVOID value,DWORD){return mode!=OptionFail&&key==WINHTTP_OPTION_REDIRECT_POLICY&&*static_cast<DWORD*>(value)==WINHTTP_OPTION_REDIRECT_POLICY_NEVER;}
 static BOOL CloseHandle(HINTERNET h){if(h==reinterpret_cast<HINTERNET>(3)){++closes;cancelled=true;}return TRUE;}
 static BOOL SendRequest(HINTERNET,LPCWSTR,DWORD,LPVOID data,DWORD n,DWORD,DWORD_PTR){body.assign(static_cast<char*>(data),n);if(mode==Throw)throw std::runtime_error("HTTP_TEST_EXCEPTION");if(mode==Slow){while(!cancelled)std::this_thread::sleep_for(std::chrono::milliseconds(1));return FALSE;}return mode!=SendFail;}
 static BOOL ReceiveResponse(HINTERNET,LPVOID){return mode!=ReceiveFail;}
 static BOOL QueryHeaders(HINTERNET,DWORD,LPCWSTR,LPVOID value,LPDWORD,LPDWORD){*static_cast<DWORD*>(value)=mode==StatusFail?500:200;return TRUE;}
 static BOOL ReadData(HINTERNET,LPVOID bytes,DWORD capacity,LPDWORD count){if(mode==ReadFail)return FALSE;
  std::string response=mode==Malformed?"ok {broken":mode==TooLarge?std::string(70000,'X'):"ok {ATC cpdlc {/data2/7//NE/CLIMB@FL350}}";
  size_t n=std::min(size_t(capacity),response.size()-offset);std::memcpy(bytes,response.data()+offset,n);offset+=n;*count=DWORD(n);return TRUE;
 }
};
int main(){unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("http check "+std::to_string(checks));};try{
 std::atomic_bool stop=false;Outbound job{1,"TEST1","ATC","cpdlc","/data2/1//N/A&B+@TEST"};
 for(auto mode:{FakeHttp::Good,FakeHttp::OpenFail,FakeHttp::ConnectFail,FakeHttp::RequestFail,FakeHttp::OptionFail,FakeHttp::SendFail,FakeHttp::ReceiveFail,FakeHttp::StatusFail,FakeHttp::Malformed,FakeHttp::TooLarge,FakeHttp::ReadFail,FakeHttp::Slow,FakeHttp::Throw}){
  FakeHttp::reset(mode);BasicHttpsTransport<FakeHttp> transport("SYNTHETIC_SECRET",true);auto before=std::chrono::steady_clock::now();auto result=transport.exchange(job,stop);
  check(std::chrono::steady_clock::now()-before<std::chrono::seconds(1));
  check(result.delivery==(mode==FakeHttp::Good?Delivery::Accepted:mode<=FakeHttp::OptionFail?Delivery::NotSubmitted:Delivery::Uncertain));
  check(FakeHttp::closes==(mode>=FakeHttp::OpenFail&&mode<FakeHttp::OptionFail?0u:1u));
  if(mode==FakeHttp::Good){check(parse(result.response).messages[0].packet=="/data2/7//NE/CLIMB@FL350");check(FakeHttp::body.find("packet=%2Fdata2%2F1%2F%2FN%2FA%26B%2B%40TEST")!=std::string::npos);}
 }
 FakeHttp::reset(FakeHttp::Good);stop=true;BasicHttpsTransport<FakeHttp> stopped("SYNTHETIC_SECRET",true);check(stopped.exchange(job,stop).delivery==Delivery::NotSubmitted);check(FakeHttp::calls==0);
  stop=false;FakeHttp::expectedHost=L"acars.sayintentions.ai";FakeHttp::reset(FakeHttp::Good);BasicHttpsTransport<FakeHttp> si("SI_SYNTHETIC_KEY",true,Provider::SayIntentions);auto siResult=si.exchange(job,stop);check(siResult.delivery==Delivery::Accepted);check(FakeHttp::body.find("logon=SI_SYNTHETIC_KEY&from=TEST1&to=ATC&type=cpdlc&packet=")==0);check(FakeHttp::body.find("SYNTHETIC_SECRET")==std::string::npos);check(parse(siResult.response).messages[0].type=="cpdlc");
 FakeHttp::reset(FakeHttp::Good);job.type="telex";job.packet="REQUEST MDSD WX";check(si.exchange(job,stop).delivery==Delivery::Accepted);check(FakeHttp::body.find("type=telex&packet=REQUEST%20MDSD%20WX")!=std::string::npos);
 FakeHttp::reset(FakeHttp::Good);BasicHttpsTransport<FakeHttp> invalid("SYNTHETIC",true,static_cast<Provider>(9));check(invalid.exchange(job,stop).delivery==Delivery::NotSubmitted);check(FakeHttp::calls==0);
 std::cout<<"HTTP_API_CHECKS="<<checks<<" PASS; MOCKED_WINHTTP_ONLY; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
