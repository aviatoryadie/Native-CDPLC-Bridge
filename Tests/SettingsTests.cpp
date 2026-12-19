#include "../Source/Controller.h"
#include "../Source/AoxNetwork.h"
#include <fstream>
#include <iostream>
#include <source_location>
using namespace nativebridge;
struct Trace {std::atomic<unsigned> requests=0;std::vector<std::string> codes;};
class Loopback:public Transport {std::shared_ptr<Trace> trace_;public:explicit Loopback(std::shared_ptr<Trace> t):trace_(t){}TransportResult exchange(const Outbound&,const std::atomic_bool&)override{++trace_->requests;return {Delivery::Accepted,"ok","SYNTHETIC_ACCEPTED"};}};
template<class F>bool wait(F fn){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);while(std::chrono::steady_clock::now()<end){if(fn())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
std::string textFile(const std::filesystem::path& p){std::ifstream file(p,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location l=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("settings check "+std::to_string(checks)+" line "+std::to_string(l.line()));};try{
 if(argc!=2)return 2;auto parent=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(parent);auto root=parent/L"PC-one";auto trace=std::make_shared<Trace>();
 auto factory=[&](const std::string& code){trace->codes.push_back(code);return std::make_unique<Loopback>(trace);};Settings desired;
 {Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.loaded();}));check(!app.settings().on);check(trace->codes.empty());desired=app.settings();desired.on=true;desired.code="SynthETIC-NOT-a-real-code";desired.callsign="test123";desired.showCode=false;desired.left=175;desired.width=680;check(app.apply(desired));
  check(wait([&]{app.tick();return app.status().linked;}));desired=app.settings();check(desired.on);check(desired.callsign=="TEST123");check(trace->codes.back()==desired.code);check(app.exportDiagnostic("1.93.0"));check(wait([&]{return !app.settingsView().exportPath.empty();}));auto report=textFile(pathFromUtf8(app.settingsView().exportPath));check(report.find(desired.code)==report.npos);check(report.find("Encryption: NONE")!=report.npos);
 }
 check(loadSettings(root).settings==desired);auto plain=textFile(root/L"BridgeSettings.ini");check(plain.find("code="+desired.code)!=plain.npos);check(plain.find("on=1")!=plain.npos);
 unsigned before=unsigned(trace->codes.size());
 {Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.status().linked;}));check(app.settings()==desired);check(trace->codes.size()==before+1);check(app.settings().on);auto off=app.settings();off.on=false;check(app.apply(off));check(wait([&]{app.tick();return app.status().reason=="STOPPED";}));check(app.diagnostic("1.93.0").find("SYNTHETIC_ACCEPTED")!=std::string::npos);}
 check(!loadSettings(root).settings.on);before=unsigned(trace->codes.size());
 {Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.loaded();}));for(unsigned n=0;n<20;++n){app.tick();std::this_thread::sleep_for(std::chrono::milliseconds(1));}check(!app.settings().on);check(trace->codes.size()==before);auto on=app.settings();on.on=true;check(app.apply(on));}
 check(loadSettings(root).settings.on);
 {Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.status().linked;}));auto cleared=app.settings();cleared.code.clear();check(app.apply(cleared));check(wait([&]{app.tick();return app.settingsView().settings.code.empty();}));check(!app.fields.ready);check(app.settings().on);}
 before=unsigned(trace->codes.size());
 {Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.loaded();}));app.tick();check(app.settings().on);check(app.reason()=="Enter your Hoppie code");check(trace->codes.size()==before);}
 auto second=parent/L"PC-two";std::filesystem::create_directory(second);std::filesystem::copy_file(root/L"BridgeSettings.ini",second/L"BridgeSettings.ini");check(loadSettings(second).ok);check(loadSettings(second).settings.on);check(loadSettings(second).settings.code.empty());
 Settings portable=desired;portable.code="CASE-Sensitive=code#TEST";check(saveSettings(second,portable));check(loadSettings(second).settings==portable);
 {Controller app(second,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.status().linked;}));check(trace->codes.back()==portable.code);}
 // Code-only configuration starts automatically when aircraft identity arrives.
 auto automatic=parent/L"automatic";Settings codeOnly;codeOnly.on=true;codeOnly.code="SYNTHETIC_CODE_ONLY";codeOnly.callsign="STALE999";check(saveSettings(automatic,codeOnly));
 {Controller app(automatic,factory,std::chrono::milliseconds(0));check(wait([&]{app.tick();return app.loaded();}));
  check(app.settings().on);check(app.settings().callsign.empty());check(app.reason()=="ON - waiting for aircraft identity (automatic)");
  app.aircraftCallsign("  auto123  ");check(wait([&]{app.tick();return app.status().linked;}));check(app.fields.callsign=="AUTO123");
  app.fields.sendCallsign=" aircraft7 ";check(wait([&]{app.tick();return app.status().linked&&app.fields.callsign=="AIRCRAFT7";}));
  app.aircraftCallsign("AUTO456");app.tick();check(app.fields.callsign=="AIRCRAFT7");
  app.suspended(true);app.tick();check(!app.fields.ready);app.suspended(false);app.tick();check(app.settings().callsign.empty());
  app.aircraftCallsign("NEXT123");check(wait([&]{app.tick();return app.status().linked&&app.fields.callsign=="NEXT123";}));
 }
 auto broken=parent/L"invalid";std::filesystem::create_directory(broken);{std::ofstream file(broken/L"BridgeSettings.ini");file<<"NHB_SETTINGS_1\non=1\non=0\n";}auto original=textFile(broken/L"BridgeSettings.ini");check(!loadSettings(broken).ok);check(textFile(broken/L"BridgeSettings.ini")==original);
 {SettingsService service(parent/L"flush");check(wait([&]{return service.view().loaded;}));for(unsigned n=0;n<50;++n){auto s=desired;s.on=(n%2)!=0;check(service.save(s)!=0);}}
 check(loadSettings(parent/L"flush").settings.on);
 auto held=parent/L"history";std::uint64_t id=0;
 {DurableStore store(held);id=store.enqueue("TEST1","ATC","cpdlc","NOT SENT");check(id!=0);check(store.holdRecovered());check(store.state().jobs.front().delivery==Delivery::NotSubmitted);check(store.archiveHeld(id));check(store.state().jobs.empty());check(std::filesystem::exists(held/L"History"/(std::to_wstring(id)+L".nhb")));}
 {DurableStore store(held);check(store.healthy());check(store.state().jobs.empty());}
 // Message chime: default ON writes no key (older builds stay compatible); OFF persists as chime=0.
 {auto chimeRoot=parent/L"chime";std::filesystem::create_directories(chimeRoot);auto file=chimeRoot/L"BridgeSettings.ini";Settings s;s.code="SYNTHETIC";check(s.chime);check(saveSettings(chimeRoot,s));check(textFile(file).find("chime")==std::string::npos);check(loadSettings(chimeRoot).settings.chime);
  s.chime=false;check(saveSettings(chimeRoot,s));check(textFile(file).find("\nchime=0\n")!=std::string::npos);auto loaded=loadSettings(chimeRoot);check(loaded.ok&&!loaded.settings.chime&&loaded.settings==s);
  auto text=textFile(file);{std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<text.substr(0,text.find("chime=0"))<<"chime=2\n";}check(!loadSettings(chimeRoot).ok);
  {std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<text<<"extra=1\n";}check(!loadSettings(chimeRoot).ok);
  {Settings o;o.chimeOutput=1;check(saveSettings(chimeRoot,o));check(textFile(file).find("\nchime_output=1\n")!=std::string::npos);auto l=loadSettings(chimeRoot);check(l.ok&&l.settings.chimeOutput==1&&l.settings.chime);
   o.chime=false;o.chimeOutput=2;check(saveSettings(chimeRoot,o));l=loadSettings(chimeRoot);check(l.ok&&l.settings==o);o.chimeOutput=3;check(!saveSettings(chimeRoot,o));
   auto t=textFile(file);{std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<t.substr(0,t.find("chime_output="))<<"chime_output=5\n";}check(!loadSettings(chimeRoot).ok);
   Settings v;v.chimeVolume=175;check(saveSettings(chimeRoot,v));check(textFile(file).find("\nchime_volume=175\n")!=std::string::npos);l=loadSettings(chimeRoot);check(l.ok&&l.settings.chimeVolume==175);
   v.chimeVolume=5;check(!saveSettings(chimeRoot,v));v.chimeVolume=201;check(!saveSettings(chimeRoot,v));v.chimeVolume=10;v.chimeOutput=2;v.chime=false;check(saveSettings(chimeRoot,v));l=loadSettings(chimeRoot);check(l.ok&&l.settings==v);
   t=textFile(file);{std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<t.substr(0,t.find("chime_volume="))<<"chime_volume=999\n";}check(!loadSettings(chimeRoot).ok);
   Settings d;check(saveSettings(chimeRoot,d));check(textFile(file).find("chime_output")==std::string::npos);check(textFile(file).find("chime_volume")==std::string::npos);}
  {std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<"NHB_SETTINGS_1\non=0\ncallsign=\ncode=X\nshow_code=1\nleft=100\ntop=650\nwidth=640\nheight=430\nchime=0\n";}check(!loadSettings(chimeRoot).ok);}
 // Follow AOX network: default ON writes no key (so older builds can still read the file); OFF persists as follow_aox=0.
 {auto followRoot=parent/L"follow-aox";std::filesystem::create_directories(followRoot);auto file=followRoot/L"BridgeSettings.ini";Settings s;s.code="SYNTHETIC";check(s.followAox);check(saveSettings(followRoot,s));check(textFile(file).find("follow_aox")==std::string::npos);check(loadSettings(followRoot).settings.followAox);
  s.followAox=false;check(saveSettings(followRoot,s));check(textFile(file).find("\nfollow_aox=0\n")!=std::string::npos);auto l=loadSettings(followRoot);check(l.ok&&!l.settings.followAox&&l.settings==s);
  // Every optional key at once still fits the settings format.
  Settings all;all.code="SYNTHETIC";all.chime=false;all.chimeOutput=2;all.chimeVolume=150;all.followAox=false;all.provider=Provider::SayIntentions;all.sayIntentionsCode="SI_SYNTHETIC";check(saveSettings(followRoot,all));l=loadSettings(followRoot);check(l.ok&&l.settings==all);
  auto text=textFile(file);{std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<text.substr(0,text.find("follow_aox="))<<"follow_aox=2\n";}check(!loadSettings(followRoot).ok);
  {std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<text<<"extra=1\n";}check(!loadSettings(followRoot).ok);
  {std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<text.substr(0,text.find("follow_aox="))<<"follow_aox=1\n";}l=loadSettings(followRoot);check(l.ok&&l.settings.followAox);
  {std::ofstream f(file,std::ios::binary|std::ios::trunc);f<<"NHB_SETTINGS_1\non=0\ncallsign=\ncode=X\nshow_code=1\nleft=100\ntop=650\nwidth=640\nheight=430\nfollow_aox=0\n";}check(!loadSettings(followRoot).ok);}
 // AOX network contract: profiles 1-3 are Hoppie networks, 4 is SayIntentions, anything else is ignored.
 {check(!aox::providerFor(0)&&!aox::providerFor(5)&&!aox::providerFor(-1));for(int p=1;p<=3;++p)check(aox::providerFor(p)==Provider::Hoppie);check(aox::providerFor(4)==Provider::SayIntentions);
  check(std::string(aox::networkName(1))=="Hoppie: VATSIM"&&std::string(aox::networkName(4))=="SayIntentions.AI"&&std::string(aox::networkName(0)).empty());
  check(aox::following(true,true,2)&&!aox::following(false,true,2)&&!aox::following(true,false,2)&&!aox::following(true,true,0));
  aox::Follower f;check(!f.want(true,false,4,Provider::Hoppie,true));check(!f.want(false,true,4,Provider::Hoppie,true));check(!f.want(true,true,0,Provider::Hoppie,true));
  check(!f.want(true,true,4,Provider::Hoppie,false));check(f.want(true,true,4,Provider::Hoppie,true)==Provider::SayIntentions);check(!f.want(true,true,4,Provider::SayIntentions,true));
  check(f.want(true,true,1,Provider::SayIntentions,true)==Provider::Hoppie);f.failed();check(!f.want(true,true,1,Provider::SayIntentions,true));check(f.want(true,true,2,Provider::SayIntentions,true)==Provider::Hoppie);
  f.failed();check(!f.want(true,true,2,Provider::SayIntentions,true));check(!f.want(false,true,2,Provider::SayIntentions,true));check(f.want(true,true,2,Provider::SayIntentions,true)==Provider::Hoppie);
  check(!f.want(true,true,3,Provider::Hoppie,true));}
 std::cout<<"SETTINGS_RESTART_CHECKS="<<checks<<" PASS; PLAINTEXT_PORTABLE; ON_OFF_RESTART_AND_CLEAR_VERIFIED; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
