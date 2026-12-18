#include "../Source/ClientSession.h"
#include <iostream>
#include <thread>
#include <cstdlib>
using namespace nativebridge;
void check(bool v,const char*why){if(!v)throw std::runtime_error(why);}
template<class F>void until(F f){for(int i=0;i<4000;++i){if(f())return;std::this_thread::sleep_for(std::chrono::milliseconds(2));}throw std::runtime_error("timeout");}
class Fake:public Transport{public:TransportResult exchange(const Outbound&,const std::atomic_bool&)override{return {Delivery::Accepted,"ok {AOX telex {SYNTHETIC TEST}}","TEST"};}};
int wmain(int argc,wchar_t**argv){try{
 check(argc==2,"root");auto root=std::filesystem::absolute(argv[1])/std::to_string(GetTickCount64());ClientSession client;
 auto call=[&](ucdu_bridge::Request&r,int owner=1,bool available=true){client.handle(owner,r,available,root,[](const std::string&){return std::make_unique<Fake>();});};
 using namespace ucdu_bridge;
 Request probe;call(probe);check(probe.code==Ok,"probe");
 Request acquire;acquire.operation=Acquire;strcpy_s(acquire.callsign,"TEST1");strcpy_s(acquire.credential,"SYNTHETIC_TEST_ONLY");
 call(acquire,1,false);check(acquire.code==Busy&&!client.active(),"legacy owner refuses acquisition");call(acquire);check(acquire.code==Ok&&acquire.session,"acquire");auto session=acquire.session;
 Request r;r.operation=Status;r.session=session;call(r,2);check(r.code==Disconnected,"other plugin refused");
 call(r);check(r.code==Pending||r.code==Ok,"status");
 Request receipt;receipt.operation=Peek;receipt.session=session;until([&]{call(receipt);return receipt.code==Ok;});check(std::string(receipt.body)=="SYNTHETIC TEST","receive");auto original=receipt;
 receipt.operation=Ack;strcpy_s(receipt.scope,"wrong");call(receipt);check(receipt.code==Invalid,"wrong scope rejected");
 receipt=original;receipt.operation=Ack;++receipt.receipt_id;call(receipt);check(receipt.code==Invalid,"wrong id rejected");
 receipt=original;receipt.operation=Ack;until([&]{call(receipt);return receipt.code==Ok;});
 Request send;send.operation=Send;send.session=session;send.request_id=1;strcpy_s(send.to,"AOX");strcpy_s(send.type,"telex");strcpy_s(send.body,"SYNTHETIC OUTBOUND");
 until([&]{call(send);return send.code==Accepted;});call(send);check(send.code==Accepted,"idempotent duplicate request");strcpy_s(send.body,"DIFFERENT");call(send);check(send.code==Invalid,"conflicting request rejected");
 Request caps;caps.operation=Capabilities;caps.session=session;call(caps);check(caps.code==Ok&&(caps.request_id&capability_cpdlc),"CPDLC capability");
 Request cp;cp.operation=Send;cp.session=session;cp.request_id=2;strcpy_s(cp.to,"ATC1");strcpy_s(cp.type,"cpdlc");strcpy_s(cp.body,"invalid");call(cp);check(cp.code==Invalid,"malformed CPDLC rejected");
 strcpy_s(cp.body,"/data2/2//Y/REQUEST LOGON");until([&]{call(cp);return cp.code==Accepted;});
 Request release;release.operation=Release;release.session=session;call(release);check(release.code==Ok,"release");until([&]{client.tick();return !client.active();});
 call(send);check(send.code==Disconnected,"stale session rejected");
 call(acquire);check(acquire.code==Ok&&acquire.session!=session,"new session unique");client.stop();until([&]{client.tick();return !client.active();});
 // Portability: deep X-Plane folders (past MAX_PATH) and X-Plane installed under a junction.
 auto exercise=[&](const std::filesystem::path& leaseRoot,const char* sign){ClientSession lease;auto cc=[&](Request& req){lease.handle(1,req,true,leaseRoot,[](const std::string&){return std::make_unique<Fake>();});};
  Request got;got.operation=Acquire;strcpy_s(got.callsign,sign);strcpy_s(got.credential,"SYNTHETIC_TEST_ONLY");cc(got);if(got.code!=Ok)throw std::runtime_error(std::string("portable acquire: ")+got.reason);
  Request peek;peek.operation=Peek;peek.session=got.session;until([&]{cc(peek);return peek.code==Ok;});peek.operation=Ack;until([&]{cc(peek);return peek.code==Ok;});
  Request out;out.operation=Send;out.session=got.session;out.request_id=1;strcpy_s(out.to,"AOX");strcpy_s(out.type,"telex");strcpy_s(out.body,"PORTABLE");until([&]{cc(out);return out.code==Accepted;});
  Request rel;rel.operation=Release;rel.session=got.session;cc(rel);check(rel.code==Ok,"portable release");until([&]{lease.tick();return !lease.active();});
  Request again;again.operation=Acquire;strcpy_s(again.callsign,sign);strcpy_s(again.credential,"SYNTHETIC_TEST_ONLY");cc(again);if(again.code!=Ok)throw std::runtime_error(std::string("portable reacquire: ")+again.reason);lease.stop();until([&]{lease.tick();return !lease.active();});};
 auto makeDir=[](const std::filesystem::path& d){if(!CreateDirectoryW(longPath(d).c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)throw std::runtime_error("fixture mkdir");};
 auto base=root/L"portable";makeDir(base);
 {auto deep=base/std::wstring(120,L'L');makeDir(deep);deep/=std::wstring(120,L'M');makeDir(deep);
  auto longRoot=deep/L"BridgeData"/L"UniversalClient";check(longRoot.wstring().size()>200,"long fixture");exercise(longRoot,"LONGPATH");}
 {auto real=base/L"real";makeDir(real);auto link=base/L"link";
  check(_wsystem((L"mklink /J \""+link.wstring()+L"\" \""+real.wstring()+L"\" >nul").c_str())==0,"create junction");
  auto linkAttrs=GetFileAttributesW(link.c_str());check(linkAttrs!=INVALID_FILE_ATTRIBUTES&&(linkAttrs&FILE_ATTRIBUTE_REPARSE_POINT),"junction fixture");
  auto xp=link/L"X-Plane 12";makeDir(xp);exercise(xp/L"BridgeData"/L"UniversalClient","JUNCTION1");
  // A link inside the bridge's own data folder is still refused.
  auto owned=base/L"owned";makeDir(owned);auto target=base/L"elsewhere";makeDir(target);
  check(_wsystem((L"mklink /J \""+(owned/L"BridgeData").wstring()+L"\" \""+target.wstring()+L"\" >nul").c_str())==0,"create owned junction");
  ClientSession refused;Request q;q.operation=Acquire;strcpy_s(q.callsign,"JUNCTION2");strcpy_s(q.credential,"SYNTHETIC_TEST_ONLY");
  refused.handle(1,q,true,owned/L"BridgeData"/L"UniversalClient",[](const std::string&){return std::make_unique<Fake>();});check(q.code==Rejected&&!refused.active(),"link inside BridgeData refused");}
 std::cout<<"PASS client lease: exclusivity, scoped receipt ack, idempotent enqueue, stale-session rejection, long X-Plane path, X-Plane under junction, link in BridgeData refused; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
