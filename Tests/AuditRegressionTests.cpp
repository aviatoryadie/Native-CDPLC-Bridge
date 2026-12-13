#include "../Source/Controller.h"
#include <fstream>
#include <iostream>
using namespace nativebridge;
struct Trace {std::mutex mutex;std::vector<Outbound> jobs;};
class Mock:public Transport {std::shared_ptr<Trace> trace_;public:explicit Mock(std::shared_ptr<Trace> t):trace_(t){}TransportResult exchange(const Outbound& j,const std::atomic_bool& stop)override{if(stop)return {Delivery::NotSubmitted,{},"STOPPED"};{std::lock_guard lock(trace_->mutex);trace_->jobs.push_back(j);}return {Delivery::Accepted,"ok","MOCK_ACCEPTED"};}};
template<class F>bool wait(F f){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(5);while(std::chrono::steady_clock::now()<until){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
std::string readFile(const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
int wmain(int argc,wchar_t** argv){if(argc!=2)return 2;auto base=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(base);unsigned failed=0,checked=0;auto result=[&](const char* name,bool pass){++checked;if(!pass)++failed;std::cout<<name<<"="<<(pass?"PASS":"FAIL")<<"\n";};
 auto trace=std::make_shared<Trace>();auto factory=[&](const Settings&){return std::make_unique<Mock>(trace);};
 // An automatic fallback identity already connected before the aircraft writes its real identity and draft.
 auto identity=base/L"identity";Settings s;s.on=true;s.code="SYNTHETIC_HOPPIE";saveSettings(identity,s);
 {Controller app(identity,factory,std::chrono::milliseconds(0));app.aircraftCallsign("N772FF");result("IDENTITY_BASELINE_READY",wait([&]{app.tick();return app.status().linked;}));
 app.fields.sendCallsign="TST001";app.fields.to="EATDSP";app.fields.type="telex";app.fields.packet="REQUEST MDSD WX";app.fields.outboundContext="TST001";++app.fields.generation;
 result("IDENTITY_TRANSITION_READY",wait([&]{app.tick();return app.settings().callsign=="TST001"&&app.status().linked;}));
 auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);while(std::chrono::steady_clock::now()<until){app.tick();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
 unsigned matches=0;{std::lock_guard lock(trace->mutex);for(const auto& job:trace->jobs)if(job.packet=="REQUEST MDSD WX"&&job.from=="TST001")++matches;}result("NEW_IDENTITY_FIRST_DRAFT_DELIVERED_ONCE",matches==1);
 auto si=app.settings();si.provider=Provider::SayIntentions;si.sayIntentionsCode.clear();app.apply(si);result("EMPTY_SI_KEY_STOPS_WORKER",wait([&]{app.tick();return app.status().reason=="STOPPED";}));
 auto report=app.diagnostic("AUDIT");result("DIAGNOSTICS_IDENTIFY_PREVIOUS_PROVIDER_OR_CLEAR_OLD_COUNTS",app.status().accepted==0||report.find("Session provider: Hoppie")!=report.npos);
 }
 // Corrupt/unsupported settings must survive startup for recovery.
 auto corrupt=base/L"corrupt";std::filesystem::create_directory(corrupt);const std::string original="NHB_SETTINGS_99\ncode=SYNTHETIC_PRESERVE_ME\n";{std::ofstream out(corrupt/L"BridgeSettings.ini",std::ios::binary);out<<original;}
 {Controller app(corrupt,factory,std::chrono::milliseconds(0));app.aircraftCallsign("N772FF");wait([&]{app.tick();return app.loaded();});result("FAILED_LOAD_DISABLES_SETTINGS_WRITES",!app.settingsWritable());auto rejected=app.settings();rejected.on=true;rejected.code="SYNTHETIC_REPLACEMENT";result("FAILED_LOAD_REJECTS_IMPLICIT_APPLY",!app.apply(rejected));result("FAILED_LOAD_EXPLAINS_RECOVERY",app.reason().find("Settings recovery required:")==0);auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(300);while(std::chrono::steady_clock::now()<until){app.tick();std::this_thread::sleep_for(std::chrono::milliseconds(2));}}
 result("UNSUPPORTED_SETTINGS_PRESERVED_AT_CONTROLLER_STARTUP",readFile(corrupt/L"BridgeSettings.ini")==original);
 std::cout<<"AUDIT_REGRESSIONS="<<checked<<" FAILURES="<<failed<<" LIVE_REQUESTS=0\n";return failed?1:0;}
