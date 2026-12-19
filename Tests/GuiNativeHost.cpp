#include "../Source/Settings.h"
#include "XPLMUtilities.h"
#include "XPLMPlugin.h"
#include "../Source/UniversalCduContract.h"
#include <windows.h>
#include <GL/gl.h>
#include <fstream>
#include <iostream>
#include <source_location>
#include <thread>
using namespace nativebridge;
template<class T>T function(HMODULE m,const char* name){auto f=GetProcAddress(m,name);if(!f)throw std::runtime_error(name);return reinterpret_cast<T>(f);}
struct Surface {HDC dc=nullptr;HBITMAP bitmap=nullptr;HGLRC gl=nullptr;
 Surface(){dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=1000;info.bmiHeader.biHeight=800;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;void* bits=nullptr;bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);SelectObject(dc,bitmap);
  PIXELFORMATDESCRIPTOR p{};p.nSize=sizeof(p);p.nVersion=1;p.dwFlags=PFD_DRAW_TO_BITMAP|PFD_SUPPORT_OPENGL|PFD_SUPPORT_GDI;p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=32;p.cAlphaBits=8;p.iLayerType=PFD_MAIN_PLANE;int format=ChoosePixelFormat(dc,&p);if(!format||!SetPixelFormat(dc,format,&p)||(gl=wglCreateContext(dc))==nullptr||!wglMakeCurrent(dc,gl))throw std::runtime_error("OFFSCREEN_OPENGL_UNAVAILABLE");glViewport(0,0,1000,800);glClearColor(0.2f,0.1f,0.2f,1);glClear(GL_COLOR_BUFFER_BIT);
 }
 ~Surface(){wglMakeCurrent(nullptr,nullptr);if(gl)wglDeleteContext(gl);if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);}
 void screenshot(const std::filesystem::path& path){std::vector<unsigned char> pixels(640*430*4);glReadPixels(100,220,640,430,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());for(size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=DWORD(file.bfOffBits+pixels.size());info.biSize=sizeof(info);info.biWidth=640;info.biHeight=430;info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<char*>(&file),sizeof(file));out.write(reinterpret_cast<char*>(&info),sizeof(info));out.write(reinterpret_cast<char*>(pixels.data()),pixels.size());}
};
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location l=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("native GUI host check "+std::to_string(checks)+" line "+std::to_string(l.line()));};try{
 if(argc<2||argc>3)return 2;const bool si=argc==3&&std::wstring(argv[2])==L"sayintentions";auto root=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(root/L"Resources/plugins/NativeHoppieBridge/win_x64");auto data=root/L"Resources/plugins/NativeHoppieBridge/BridgeData";
 Settings settings;settings.code="HOST_SYNTHETIC_NOT_REAL";settings.on=false;if(si){settings.provider=Provider::SayIntentions;settings.sayIntentionsCode="HOST_SI_SYNTHETIC_NOT_REAL";}check(saveSettings(data,settings));Surface surface;
 wchar_t current[2048]{};GetCurrentDirectoryW(2048,current);auto folder=std::filesystem::path(current);auto priorHttp=GetModuleHandleW(L"WINHTTP.dll");if(priorHttp){wchar_t priorPath[2048]{};GetModuleFileNameW(priorHttp,priorPath,2048);check(std::filesystem::path(priorPath).parent_path()==folder);}
 auto http=LoadLibraryW((folder/L"WINHTTP.dll").c_str());check(http!=nullptr);wchar_t module[2048]{};GetModuleFileNameW(GetModuleHandleW(L"WINHTTP.dll"),module,2048);check(std::filesystem::path(module).parent_path()==folder);auto httpCount=function<unsigned(*)()>(http,"MockRequestCount");auto lastBody=function<void(*)(char*,int)>(http,"MockLastBody");auto lastHost=function<void(*)(char*,int)>(http,"MockLastHost");
 auto sdk=LoadLibraryW((folder/L"XPLM_64.dll").c_str());check(sdk!=nullptr);auto reset=function<void(*)(int,int)>(sdk,"StubReset");auto setRoot=function<void(*)(const char*)>(sdk,"StubRoot");auto count=function<int(*)()>(sdk,"StubCount");auto wrongThread=function<int(*)()>(sdk,"StubWrongThread");auto read=function<int(*)(int,void*,int,int)>(sdk,"StubRead");auto write=function<void(*)(int,void*,int,int)>(sdk,"StubWrite");auto getInt=function<int(*)(int)>(sdk,"StubInt");auto setInt=function<void(*)(int,int)>(sdk,"StubSetInt");auto pump=function<void(*)()>(sdk,"StubPump");auto sounds=function<int(*)()>(sdk,"StubSounds");auto headsetSounds=function<int(*)()>(sdk,"StubHeadsetSounds");auto soundBytes=function<unsigned(*)()>(sdk,"StubSoundBytes");auto draw=function<void(*)()>(sdk,"StubDraw");auto menu=function<void(*)(int)>(sdk,"StubMenu");auto mouse=function<void(*)(int,int,int)>(sdk,"StubMouse");auto key=function<void(*)(char,int,char)>(sdk,"StubKey");auto hide=function<void(*)()>(sdk,"StubHide");auto windowRect=function<void(*)(int*)>(sdk,"StubWindowRect");
 auto fixtureFile=(root/L"Resources/plugins/NativeHoppieBridge/win_x64/NativeHoppieBridge.xpl").u8string();std::string fixturePath(fixtureFile.begin(),fixtureFile.end());setRoot(fixturePath.c_str());
 using Start=int(*)(char*,char*,char*);using Stop=void(*)();HMODULE plugin=nullptr;Start start=nullptr;Stop stop=nullptr;
 auto load=[&]{plugin=LoadLibraryW((folder/L"NativeHoppieBridge.xpl").c_str());check(plugin!=nullptr);start=function<Start>(plugin,"XPluginStart");stop=function<Stop>(plugin,"XPluginStop");};
 auto runFrame=[&]{pump();draw();glFinish();std::this_thread::sleep_for(std::chrono::milliseconds(5));};
 auto wait=[&](auto fn){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(12);while(std::chrono::steady_clock::now()<until){runFrame();if(fn())return true;}return false;};
 auto stringField=[&](int n){char bytes[4096]{};int length=read(n,bytes,0,sizeof(bytes)-1);return std::string(bytes,size_t(std::max(0,length)));};
 char name[256]{},signature[256]{},description[256]{};load();reset(1,0);check(start(name,signature,description)==0);check(count()==0);for(int fail=1;fail<=20;++fail){reset(0,fail);check(start(name,signature,description)==0);check(count()==0);}check(httpCount()==0);
 reset(0,0);check(start(name,signature,description)==1);check(count()==20);check(sounds()==0&&getInt(19)==0);check(wait([&]{return stringField(1)=="OFF";}));check(httpCount()==0);check(getInt(17)==0);menu(1);runFrame();runFrame();{int rect[4]{};windowRect(rect);check(rect[0]==100&&rect[1]==650&&rect[2]==740&&rect[3]==220);}
 GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);check(viewport[0]==0&&viewport[1]==0&&viewport[2]==1000&&viewport[3]==800);unsigned char top[4]{},bottom[4]{};glReadPixels(110,640,1,1,GL_RGBA,GL_UNSIGNED_BYTE,top);glReadPixels(110,230,1,1,GL_RGBA,GL_UNSIGNED_BYTE,bottom);check(top[0]<40&&bottom[0]<40);check(glGetError()==GL_NO_ERROR);
 mouse(28,64,1);runFrame();mouse(28,64,0);runFrame();check(wait([&]{return getInt(17)==1;}));check(loadSettings(data).settings.on);check(httpCount()>=1);char host[256]{};lastHost(host,sizeof(host));check(std::string(host)==(si?"acars.sayintentions.ai":"www.hoppie.nl"));check(stringField(18).find(si?"Provider: SayIntentions.AI":"Provider: Hoppie")!=std::string::npos);
 auto writeString=[&](int n,const std::string& s){write(n,const_cast<char*>(s.data()),0,int(s.size()));};writeString(8,"  aircraft7  ");writeString(5," atc ");writeString(6,"CPDLC");writeString(7,"/data2/11//N/TEST");check(wait([&]{return stringField(14)=="/data2/12//NE/TEST@FL350";}));check(wait([&]{return sounds()==1;}));check(getInt(19)==1);check(soundBytes()>20000);check(stringField(12)=="ATC");check(stringField(9)=="AIRCRAFT7");char sentBody[4096]{};lastBody(sentBody,sizeof(sentBody));check(std::string(sentBody).find("from=AIRCRAFT7&")!=std::string::npos);setInt(15,1);check(wait([&]{return stringField(14)=="NATIVE TEST REPLY";}));check(wait([&]{return sounds()==2;}));check(getInt(19)==2);check(headsetSounds()==0);setInt(15,1);check(wait([&]{return stringField(14).empty();}));
 surface.screenshot(folder/L"Bridge-ImGui-Preview.bmp");
 mouse(200,132,1);runFrame();mouse(200,132,0);runFrame();key(0,xplm_ControlFlag|xplm_DownFlag,XPLM_VK_A);runFrame();key(0,xplm_ControlFlag|xplm_UpFlag,XPLM_VK_A);runFrame();key(0,xplm_UpFlag,0);runFrame();
 const std::string inserted="INSERTED_TEST_CODE";for(char c:inserted){key(c,xplm_DownFlag,c>='a'&&c<='z'?char(c-'a'+'A'):c);runFrame();key(c,xplm_UpFlag,c>='a'&&c<='z'?char(c-'a'+'A'):c);runFrame();}mouse(500,20,1);runFrame();mouse(500,20,0);runFrame();
 check(wait([&]{auto s=loadSettings(data);return s.ok&&s.settings.activeCode()==inserted;}));check(wait([&]{return getInt(17)==1;}));
 mouse(200,132,1);runFrame();mouse(200,132,0);runFrame();key(0,xplm_ControlFlag|xplm_DownFlag,XPLM_VK_A);runFrame();key(0,xplm_ControlFlag|xplm_UpFlag,XPLM_VK_A);runFrame();key(0,xplm_UpFlag,0);runFrame();
 const std::string closed="CLOSE_WINDOW_TEST";for(char c:closed){key(c,xplm_DownFlag,c);runFrame();key(c,xplm_UpFlag,c);runFrame();}hide();runFrame();check(wait([&]{auto s=loadSettings(data);return s.ok&&s.settings.activeCode()==closed;}));check(wait([&]{return getInt(17)==1;}));
 menu(3);check(wait([&]{if(!std::filesystem::exists(data/L"Reports"))return false;for(auto& f:std::filesystem::directory_iterator(data/L"Reports"))if(f.path().extension()==L".txt")return true;return false;}));
 bool finalReport=false;for(auto& file:std::filesystem::directory_iterator(data/L"Reports")){if(file.path().extension()!=L".txt")continue;std::ifstream in(file.path());std::string text{std::istreambuf_iterator<char>(in),{}};check(text.find(inserted)==text.npos);check(text.find(closed)==text.npos);check(text.find(settings.code)==text.npos);if(si)check(text.find(settings.sayIntentionsCode)==text.npos);finalReport=true;}check(finalReport);check(wrongThread()==0);
 stop();FreeLibrary(plugin);auto before=httpCount();check(loadSettings(data).settings.on);reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return getInt(17)==1;}));check(httpCount()>before);char body[4096]{};lastBody(body,sizeof(body));check(std::string(body).find("logon=CLOSE_WINDOW_TEST&")!=std::string::npos);menu(1);runFrame();runFrame();
 mouse(200,132,1);runFrame();mouse(200,132,0);runFrame();key(0,xplm_ControlFlag|xplm_DownFlag,XPLM_VK_A);runFrame();key(0,xplm_ControlFlag|xplm_UpFlag,XPLM_VK_A);runFrame();key(0,xplm_UpFlag,0);runFrame();
 for(char c:std::string("INVALID INTERNAL SPACE")){key(c,xplm_DownFlag,c);runFrame();key(c,xplm_UpFlag,c);runFrame();}
 mouse(28,64,1);runFrame();mouse(28,64,0);runFrame();
 check(wait([&]{auto s=loadSettings(data);return s.ok&&!s.settings.on&&getInt(17)==0;}));check(loadSettings(data).settings.activeCode()=="CLOSE_WINDOW_TEST");
 before=httpCount();for(unsigned n=0;n<30;++n)runFrame();check(httpCount()==before);
 menu(2);check(wait([&]{return getInt(17)==1;}));menu(2);check(wait([&]{auto s=loadSettings(data);return s.ok&&!s.settings.on&&getInt(17)==0;}));stop();FreeLibrary(plugin);
 before=httpCount();reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return stringField(1)=="OFF";}));for(unsigned n=0;n<20;++n)runFrame();check(httpCount()==before);check(getInt(17)==0);check(wrongThread()==0);stop();check(count()==0);FreeLibrary(plugin);
 std::cerr<<"CLIENT_LIFECYCLE_BEGIN\n";
 // Unrelated simulator messages must not terminate an acquired CDU session.
 reset(0,0);load();check(start(name,signature,description)==1);
 check(wait([&]{return stringField(1)=="OFF";}));
 auto receive=function<void(*)(XPLMPluginID,int,void*)>(plugin,"XPluginReceiveMessage");
 ucdu_bridge::Request acquire;acquire.operation=ucdu_bridge::Acquire;
 strcpy_s(acquire.callsign,"TESTCDU");strcpy_s(acquire.credential,"SYNTHETIC_CLIENT_ONLY");
 SetLastError(0);receive(42,ucdu_bridge::message,&acquire);if(acquire.code!=ucdu_bridge::Ok){auto le=GetLastError();auto d=stringField(18);std::cerr<<"ACQUIRE_DIAG code="<<acquire.code<<" lastError="<<le<<" reason="<<acquire.reason<<"\n";for(auto k:{"Requested ON","Settings loaded","Outbound draft present","Provider transition","Status: ","Worker reason"}){auto p=d.find(k);if(p!=d.npos)std::cerr<<"  "<<d.substr(p,d.find('\n',p)-p)<<"\n";}}check(acquire.code==ucdu_bridge::Ok);
 auto sessionAlive=[&]{ucdu_bridge::Request r;r.operation=ucdu_bridge::Status;r.session=acquire.session;receive(42,ucdu_bridge::message,&r);return r.code==ucdu_bridge::Ok||r.code==ucdu_bridge::Pending;};
 check(sessionAlive());
 receive(XPLM_PLUGIN_XPLANE,XPLM_MSG_SCENERY_LOADED,nullptr);check(sessionAlive());
 receive(XPLM_PLUGIN_XPLANE,999999,nullptr);check(sessionAlive());
 receive(43,XPLM_MSG_PLANE_UNLOADED,nullptr);check(sessionAlive());
 receive(XPLM_PLUGIN_XPLANE,XPLM_MSG_PLANE_UNLOADED,reinterpret_cast<void*>(1));check(sessionAlive());
 receive(XPLM_PLUGIN_XPLANE,XPLM_MSG_PLANE_UNLOADED,nullptr);check(!sessionAlive());
 stop();FreeLibrary(plugin);
 std::cerr<<"CLIENT_LIFECYCLE_PASS\n";
 // Chime OFF: messages still surface and count on aoxbridge/message_alert, but no sound plays.
 {auto quiet=settings;quiet.on=true;quiet.chime=false;check(saveSettings(data,quiet));check(!loadSettings(data).settings.chime);auto quietStore=providerStore(data,quiet.provider);
  {DurableStore store(quietStore);auto id=store.enqueue("TEST123","DSP","telex","ARM_POLL");check(id&&store.begin(id)&&store.finish(id,Delivery::Accepted,"ok"));}
  reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return getInt(17)==1;}));
  auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);while(std::chrono::steady_clock::now()<until&&getInt(19)==0)runFrame();
  check(getInt(19)>=1);check(!stringField(14).empty());check(sounds()==0&&headsetSounds()==0);check(stringField(18).find("Message chime: OFF")!=std::string::npos);
  stop();FreeLibrary(plugin);std::filesystem::remove_all(quietStore);check(saveSettings(data,settings));}
 // Chime to speaker and headset: one sound on each bus per message.
 {auto quiet=settings;quiet.on=true;quiet.chimeOutput=2;quiet.chimeVolume=150;check(saveSettings(data,quiet));check(loadSettings(data).settings.chimeOutput==2);auto quietStore=providerStore(data,quiet.provider);
  {DurableStore store(quietStore);auto id=store.enqueue("TEST123","DSP","telex","ARM_POLL");check(id&&store.begin(id)&&store.finish(id,Delivery::Accepted,"ok"));}
  reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return getInt(17)==1;}));
  auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);while(std::chrono::steady_clock::now()<until&&getInt(19)==0)runFrame();
  check(getInt(19)>=1);check(!stringField(14).empty());check(sounds()>=1&&sounds()==headsetSounds()&&sounds()==getInt(19));check(stringField(18).find("Chime output: Speaker and headset")!=std::string::npos);check(stringField(18).find("Chime volume: 150%")!=std::string::npos);check(stringField(18).find("New message alerts this session: ")!=std::string::npos);check(stringField(18).find("HOST_SYNTHETIC_NOT_REAL")==std::string::npos);
  stop();FreeLibrary(plugin);std::filesystem::remove_all(quietStore);check(saveSettings(data,settings));}
 // Follow AOX: the Service follows AeroOpsX/acars/network_profile (all Hoppie networks map to
 // Hoppie, 4 to SayIntentions); 0 or a missing DataRef keep the current choice; follow_aox=0 is manual.
 {auto aoxNetwork=function<void(*)(int,int)>(sdk,"StubAoxNetwork");const Provider own=settings.provider,other=si?Provider::Hoppie:Provider::SayIntentions;const int otherProfile=si?2:4,ownProfile=si?4:1;
  auto provider=[&]{auto s=loadSettings(data);return s.ok?s.settings.provider:Provider(-1);};auto diag=[&](const char* text){return stringField(18).find(text)!=std::string::npos;};
  check(saveSettings(data,settings));reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return stringField(1)=="OFF";}));check(diag("Follow AOX network: ON"));check(diag("AOX network: not detected"));check(provider()==own);
  aoxNetwork(1,otherProfile);check(wait([&]{return provider()==other&&diag(si?"AOX network: Hoppie: IVAO":"AOX network: SayIntentions.AI");}));check(stringField(18).find(si?"Provider: Hoppie":"Provider: SayIntentions.AI")!=std::string::npos);
  aoxNetwork(1,ownProfile);check(wait([&]{return provider()==own;}));
  aoxNetwork(1,0);check(wait([&]{return diag("AOX network: no network selected");}));aoxNetwork(1,7);for(unsigned n=0;n<30;++n)runFrame();check(provider()==own);
  aoxNetwork(0,0);check(wait([&]{return diag("AOX network: not detected");}));check(provider()==own);check(wrongThread()==0);stop();FreeLibrary(plugin);
  auto manual=settings;manual.followAox=false;check(saveSettings(data,manual));reset(0,0);aoxNetwork(1,otherProfile);load();check(start(name,signature,description)==1);check(wait([&]{return diag("Follow AOX network: OFF");}));
  for(unsigned n=0;n<60;++n)runFrame();check(provider()==own);check(!loadSettings(data).settings.followAox);stop();FreeLibrary(plugin);check(saveSettings(data,settings));}
 // Scheduled poll storage failures must reach actual DataRefs, even with no jobs.
 settings.on=true;check(saveSettings(data,settings));auto storeRoot=providerStore(data,settings.provider);
 {DurableStore store(storeRoot);auto id=store.enqueue("TEST123","DSP","telex","ARM_POLL");check(id&&store.begin(id)&&store.finish(id,Delivery::Accepted,"ok"));}
 reset(0,0);load();check(start(name,signature,description)==1);check(wait([&]{return getInt(17)==1;}));
 {Handle locked(CreateFileW((storeRoot/L"store.next").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));check(locked.h!=INVALID_HANDLE_VALUE);
  auto until=std::chrono::steady_clock::now()+std::chrono::seconds(22);while(std::chrono::steady_clock::now()<until)runFrame();
  check(getInt(17)==0);check(stringField(1)=="STORE_FLUSH_FAILED");check(stringField(18).find("Connected: 0")!=std::string::npos);
 }
 stop();FreeLibrary(plugin);
 // The actual plugin must not rewrite unsupported settings via automatic identity,
 // menu actions, or geometry saves while in the recovery state.
 const std::string badSettings="NHB_SETTINGS_99\ncode=SYNTHETIC_PRESERVE_ORIGINAL\n";
 {std::ofstream out(data/L"BridgeSettings.ini",std::ios::binary);out<<badSettings;}
 before=httpCount();reset(0,0);load();check(start(name,signature,description)==1);
 check(wait([&]{return stringField(1).find("Settings recovery required:")==0;}));
 check(stringField(18).find("Session provider: NONE")!=std::string::npos);
 menu(1);menu(2);writeString(8,"RECOVER7");for(unsigned n=0;n<150;++n)runFrame();
 check(httpCount()==before);check(getInt(17)==0);check(stringField(18).find("Settings loaded: 0")!=std::string::npos);
 stop();check(count()==0);FreeLibrary(plugin);
 {std::ifstream in(data/L"BridgeSettings.ini",std::ios::binary);std::string actual{std::istreambuf_iterator<char>(in),{}};check(actual==badSettings);}
 FreeLibrary(sdk);FreeLibrary(http);
 std::cout<<"PROVIDER="<<(si?"SAYINTENTIONS":"HOPPIE")<<" NATIVE_IMGUI_HOST_CHECKS="<<checks<<" PASS; ACTUAL_PLUGIN_MODULE_RESTART_ON_OFF_INPUT_AND_DIAGNOSTICS; MOCK_HTTP_ONLY; LIVE_REQUESTS=0; SIMULATOR_NOT_LAUNCHED\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<" error="<<GetLastError()<<"\n";return 1;}}
