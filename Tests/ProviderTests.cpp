#include "../Source/Controller.h"
#include <fstream>
#include <iostream>
#include <source_location>
using namespace nativebridge;
struct Trace {std::mutex mutex;std::vector<Settings> factories;std::vector<std::pair<Provider,Outbound>> requests;};
class MockTransport:public Transport {
 std::shared_ptr<Trace> trace_;Provider provider_;
public:
 MockTransport(std::shared_ptr<Trace> t,Provider p):trace_(t),provider_(p){}
 TransportResult exchange(const Outbound& j,const std::atomic_bool& stop)override{
  if(stop)return {Delivery::NotSubmitted,{},"STOPPED"};
  {std::lock_guard lock(trace_->mutex);trace_->requests.emplace_back(provider_,j);}
  return {Delivery::Accepted,j.type=="ping"?"ok":"ok {ATC cpdlc {/data2/42//NE/CLIMB@FL350}} {DSP telex {SYNTHETIC WX REPLY}}","MOCK_ACCEPTED"};
 }
};
template<class F>bool wait(F f){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(8);while(std::chrono::steady_clock::now()<until){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
std::string readFile(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location loc=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("provider check "+std::to_string(checks)+" line "+std::to_string(loc.line()));};try{
 if(argc!=2)return 2;auto root=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(root);
 auto legacy=root/L"legacy";std::filesystem::create_directory(legacy);{std::ofstream f(legacy/L"BridgeSettings.ini");f<<"NHB_SETTINGS_1\non=0\ncallsign=OLD123\ncode=HOPPIE_ONLY_SYNTHETIC\nshow_code=0\nleft=100\ntop=650\nwidth=640\nheight=430\n";}
 auto loaded=loadSettings(legacy);check(loaded.ok);check(loaded.settings.provider==Provider::Hoppie);check(loaded.settings.sayIntentionsCode.empty());check(loaded.settings.code=="HOPPIE_ONLY_SYNTHETIC");
 check(saveSettings(legacy,loaded.settings));check(readFile(legacy/L"BridgeSettings.ini").find("NHB_SETTINGS_2")==0);
 Settings desired;desired.code="HOPPIE_ONLY_SYNTHETIC";desired.sayIntentionsCode="SI_ONLY_SYNTHETIC";desired.provider=Provider::SayIntentions;check(saveSettings(root,desired));check(loadSettings(root).settings==desired);check(desired.activeCode()==desired.sayIntentionsCode);desired.provider=Provider::Hoppie;check(desired.activeCode()==desired.code);check(providerStore(root,Provider::Hoppie)!=providerStore(root,Provider::SayIntentions));
 auto bad=desired;bad.provider=static_cast<Provider>(5);check(!saveSettings(root,bad));check(!validSettings(bad));
 // Old outbound state must remain held in the original Hoppie store.
 {DurableStore store(root);check(store.healthy());check(store.enqueue("TEST123","ATC","cpdlc","OLD_HOPPIE_HELD")!=0);}
 desired.on=true;check(saveSettings(root,desired));auto trace=std::make_shared<Trace>();
 auto factory=[&](const Settings& s){std::lock_guard lock(trace->mutex);trace->factories.push_back(s);return std::make_unique<MockTransport>(trace,s.provider);};
 {
  Controller app(root,factory,std::chrono::milliseconds(0));app.aircraftCallsign("TEST123");check(wait([&]{app.tick();return app.status().linked;}));check(app.held().size()==1);
  app.fields.to="ATC";app.fields.type="telex";app.fields.packet="STALE_DRAFT";app.fields.outboundContext="TEST123";++app.fields.generation;
  auto si=app.settings();si.provider=Provider::SayIntentions;check(app.apply(si));check(app.fields.packet.empty());check(!app.fields.ready);
  check(wait([&]{app.tick();return app.status().linked&&app.settings().provider==Provider::SayIntentions;}));check(app.held().empty());
  auto report=app.diagnostic("TEST");check(report.find("Provider: SayIntentions.AI")!=report.npos);check(report.find("https://acars.sayintentions.ai/")!=report.npos);check(report.find(desired.code)==report.npos);check(report.find(desired.sayIntentionsCode)==report.npos);
  {std::lock_guard lock(trace->mutex);check(trace->factories.back().activeCode()=="SI_ONLY_SYNTHETIC");}
  app.fields.to="ATC";app.fields.type="cpdlc";app.fields.packet="/data2/41//N/REQUEST@FL350";app.fields.outboundContext="TEST123";++app.fields.generation;
  check(wait([&]{app.tick();return app.fields.inPacket=="/data2/42//NE/CLIMB@FL350";}));check(app.status().outboundAccepted==1);check(app.fields.from=="ATC");app.fields.clear=1;check(wait([&]{app.tick();return app.fields.inPacket=="SYNTHETIC WX REPLY";}));
  // Switching away clears the visible SI inbox but preserves the durable SI reply.
  auto hoppie=app.settings();hoppie.provider=Provider::Hoppie;check(app.apply(hoppie));check(app.fields.inPacket.empty());check(wait([&]{app.tick();return app.status().linked&&app.held().size()==1;}));check(app.fields.inPacket.empty());
  si=app.settings();si.provider=Provider::SayIntentions;check(app.apply(si));check(wait([&]{app.tick();return app.status().linked&&app.fields.inPacket=="SYNTHETIC WX REPLY";}));app.fields.clear=1;check(wait([&]{app.tick();return app.fields.inPacket.empty();}));
  // Empty SI key cannot fall back to the saved Hoppie credential.
  si=app.settings();si.sayIntentionsCode.clear();check(app.apply(si));check(wait([&]{app.tick();return app.status().reason=="STOPPED";}));check(app.reason()=="Enter your SayIntentions ACARS key");check(!app.fields.ready);
 }
 {std::lock_guard lock(trace->mutex);unsigned sent=0;for(const auto& [provider,j]:trace->requests){check(j.packet!="STALE_DRAFT");check(j.packet!="OLD_HOPPIE_HELD");if(j.type=="cpdlc"){++sent;check(provider==Provider::SayIntentions);check(j.packet=="/data2/41//N/REQUEST@FL350");}}check(sent==1);for(const auto& s:trace->factories)check(s.activeCode()==(s.provider==Provider::SayIntentions?"SI_ONLY_SYNTHETIC":"HOPPIE_ONLY_SYNTHETIC"));}
 {DurableStore store(root);check(store.healthy());check(store.state().jobs.size()==1);check(store.state().jobs[0].packet=="OLD_HOPPIE_HELD");check(store.state().responses.empty());}
 {DurableStore store(providerStore(root,Provider::SayIntentions));check(store.healthy());check(store.state().jobs.empty());check(store.state().responses.empty());}
 check(loadSettings(root).settings.provider==Provider::SayIntentions);check(loadSettings(root).settings.code=="HOPPIE_ONLY_SYNTHETIC");check(loadSettings(root).settings.sayIntentionsCode.empty());
 std::cout<<"PROVIDER_CHECKS="<<checks<<" PASS; MIGRATION_CREDENTIALS_ROUTING_QUEUE_AND_INBOX_ISOLATION; MOCK_TRANSPORT_ONLY; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
