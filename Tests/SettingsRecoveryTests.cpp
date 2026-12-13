#include "../Source/Controller.h"
#include <fstream>
#include <iostream>
#include <source_location>
using namespace nativebridge;
class NeverTransport:public Transport {public:TransportResult exchange(const Outbound&,const std::atomic_bool&)override{throw std::runtime_error("UNEXPECTED_TRANSPORT");}};
template<class F>bool wait(F fn){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);while(std::chrono::steady_clock::now()<end){if(fn())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
std::string bytes(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location location=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("Recovery check "+std::to_string(checks)+" line "+std::to_string(location.line()));};try{
 if(argc!=2)return 2;auto base=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(base);unsigned factories=0;
 auto factory=[&](const Settings&){++factories;return std::make_unique<NeverTransport>();};
 const std::vector<std::string> invalid={"NHB_SETTINGS_99\ncode=SYNTHETIC_KEEP\n","NHB_SETTINGS_2\non=1\non=0\n","NHB_SETTINGS_1\non=1\n","",std::string("NHB_SETTINGS_2\ncode=")+char(0)+"\n"};unsigned n=0;
 for(const auto& original:invalid){auto root=base/('c'+std::to_string(n++));std::filesystem::create_directory(root);auto path=root/L"BridgeSettings.ini";{std::ofstream out(path,std::ios::binary);out<<original;}
  {Controller app(root,factory);app.aircraftCallsign("AUTO123");check(wait([&]{app.tick();return app.loaded();}));check(!app.settingsWritable());check(!app.status().linked);auto next=app.settings();next.on=true;next.code="SYNTHETIC_NEW";next.left=250;check(!app.apply(next));check(app.exportDiagnostic("TEST"));check(wait([&]{app.tick();return !app.settingsView().exportPath.empty();}));for(unsigned i=0;i<20;++i)app.tick();check(!app.settingsWritable());check(app.reason().find("Settings recovery required:")==0);check(bytes(path)==original);}
  check(bytes(path)==original);
 }
 auto root=base/L"locked";Settings settings;settings.code="SYNTHETIC_LOCKED";settings.on=true;check(saveSettings(root,settings));auto path=root/L"BridgeSettings.ini";auto original=bytes(path);
 Handle lock(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));check(lock.h!=INVALID_HANDLE_VALUE);
 {Controller app(root,factory);app.aircraftCallsign("AUTO456");check(wait([&]{app.tick();return app.loaded();}));check(!app.settingsWritable());check(app.reason().find("SETTINGS_READ_FAILED")!=std::string::npos);CloseHandle(lock.h);lock.h=INVALID_HANDLE_VALUE;auto next=app.settings();next.width=700;check(!app.apply(next));for(unsigned i=0;i<40;++i)app.tick();check(bytes(path)==original);check(!app.status().linked);}
 check(bytes(path)==original);check(factories==0);
 std::cout<<"SETTINGS_RECOVERY_CHECKS="<<checks<<" PASS; UNSUPPORTED_MALFORMED_EMPTY_NUL_LOCKED_FILES_PRESERVED; NO_TRANSPORT_CREATED; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
