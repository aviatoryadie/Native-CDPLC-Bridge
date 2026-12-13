#include "../Source/ClientSession.h"
#include <iostream>
#include <thread>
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
 std::cout<<"PASS client lease: exclusivity, scoped receipt ack, idempotent enqueue, stale-session rejection; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
