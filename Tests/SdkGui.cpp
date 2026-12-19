#include "XPLMDataAccess.h"
#include "XPLMUtilities.h"
#include "XPLMPlugin.h"
#include "XPLMProcessing.h"
#include "XPLMMenus.h"
#include "XPLMDisplay.h"
#include "XPLMGraphics.h"
#include "XPLMSound.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
struct Entry {bool used=false;XPLMGetDatab_f read=nullptr;XPLMSetDatab_f write=nullptr;XPLMGetDatai_f readInt=nullptr;XPLMSetDatai_f writeInt=nullptr;void* context=nullptr;};
static std::array<Entry,32> entries;static int collision=0,failAt=0,attempt=0;static XPLMFlightLoop_f loop=nullptr;static XPLMMenuHandler_f menuHandler=nullptr;
static std::string pluginPath;static DWORD sdkThread=0;static int wrongThread=0;
static void threadCheck(){if(sdkThread&&GetCurrentThreadId()!=sdkThread)++wrongThread;}
struct Window {XPLMCreateWindow_t params{};bool alive=false;std::string title;};static Window window;static XPLMWindowID focus=nullptr;
static std::string flightId="TEST123";static int flightRef=0;
// Synthetic AeroOpsX network DataRef (AeroOpsX/acars/network_profile); absent unless a test publishes it.
static int aoxPresent=0,aoxProfile=0,aoxRef=0;
XPLM_API XPLMDataRef XPLMFindDataRef(const char* name){threadCheck();if(std::string(name)=="sim/cockpit2/radios/actuators/flight_id")return &flightRef;if(aoxPresent&&std::string(name)=="AeroOpsX/acars/network_profile")return &aoxRef;return collision?reinterpret_cast<XPLMDataRef>(1):nullptr;}
XPLM_API int XPLMIsDataRefGood(XPLMDataRef ref){threadCheck();return ref==&flightRef||(ref==&aoxRef&&aoxPresent);}
XPLM_API XPLMDataTypeID XPLMGetDataRefTypes(XPLMDataRef ref){threadCheck();return ref==&aoxRef?xplmType_Int:ref==&flightRef?xplmType_Data:xplmType_Unknown;}
XPLM_API int XPLMGetDatai(XPLMDataRef ref){threadCheck();return ref==&aoxRef&&aoxPresent?aoxProfile:0;}
XPLM_API int XPLMGetDatab(XPLMDataRef,void* out,int offset,int count){threadCheck();if(!out)return int(flightId.size());if(offset<0||count<0||size_t(offset)>=flightId.size())return 0;auto n=std::min(size_t(count),flightId.size()-size_t(offset));std::memcpy(out,flightId.data()+offset,n);return int(n);}
XPLM_API XPLMDataRef XPLMRegisterDataAccessor(const char*,XPLMDataTypeID,int,XPLMGetDatai_f ri,XPLMSetDatai_f wi,XPLMGetDataf_f,XPLMSetDataf_f,XPLMGetDatad_f,XPLMSetDatad_f,XPLMGetDatavi_f,XPLMSetDatavi_f,XPLMGetDatavf_f,XPLMSetDatavf_f,XPLMGetDatab_f read,XPLMSetDatab_f write,void* context,void*){threadCheck();if(++attempt==failAt)return nullptr;for(auto& e:entries)if(!e.used){e={true,read,write,ri,wi,context};return &e;}return nullptr;}
XPLM_API void XPLMUnregisterDataAccessor(XPLMDataRef ref){threadCheck();static_cast<Entry*>(ref)->used=false;}
XPLM_API void XPLMDebugString(const char*){threadCheck();}
XPLM_API XPLMPluginID XPLMGetMyID(){threadCheck();return 1;}
XPLM_API void XPLMGetPluginInfo(XPLMPluginID,char*,char* path,char*,char*){threadCheck();if(path)std::strcpy(path,pluginPath.c_str());}
XPLM_API void XPLMRegisterFlightLoopCallback(XPLMFlightLoop_f f,float,void*){threadCheck();loop=f;}
XPLM_API void XPLMUnregisterFlightLoopCallback(XPLMFlightLoop_f,void*){threadCheck();loop=nullptr;}
XPLM_API XPLMMenuID XPLMFindPluginsMenu(){threadCheck();return reinterpret_cast<XPLMMenuID>(1);}
XPLM_API XPLMMenuID XPLMCreateMenu(const char*,XPLMMenuID,int,XPLMMenuHandler_f f,void*){threadCheck();menuHandler=f;return reinterpret_cast<XPLMMenuID>(2);}
XPLM_API void XPLMDestroyMenu(XPLMMenuID){threadCheck();menuHandler=nullptr;}
XPLM_API int XPLMAppendMenuItem(XPLMMenuID,const char*,void*,int){threadCheck();return 0;}
XPLM_API void XPLMRemoveMenuItem(XPLMMenuID,int){threadCheck();}
XPLM_API void XPLMCheckMenuItem(XPLMMenuID,int,XPLMMenuCheck){threadCheck();}
XPLM_API XPLMWindowID XPLMCreateWindowEx(XPLMCreateWindow_t* p){threadCheck();window.params=*p;window.alive=true;return &window;}
XPLM_API void XPLMDestroyWindow(XPLMWindowID){threadCheck();window.alive=false;focus=nullptr;}
static int monitorCount=1;
XPLM_API void XPLMGetAllMonitorBoundsGlobal(XPLMReceiveMonitorBoundsGlobal_f f,void* ref){threadCheck();for(int i=0;i<monitorCount;++i)f(i,i*1920,1080,(i+1)*1920,0,ref);}
XPLM_API void XPLMGetScreenBoundsGlobal(int* left,int* top,int* right,int* bottom){threadCheck();if(left)*left=0;if(top)*top=1080;if(right)*right=1920*std::max(1,monitorCount);if(bottom)*bottom=0;}
XPLM_API void XPLMGetWindowGeometry(XPLMWindowID,int* left,int* top,int* right,int* bottom){threadCheck();if(left)*left=window.params.left;if(top)*top=window.params.top;if(right)*right=window.params.right;if(bottom)*bottom=window.params.bottom;}
XPLM_API void XPLMSetWindowIsVisible(XPLMWindowID,int value){threadCheck();window.params.visible=value;}
XPLM_API int XPLMGetWindowIsVisible(XPLMWindowID){threadCheck();return window.alive&&window.params.visible;}
XPLM_API void XPLMSetWindowTitle(XPLMWindowID,const char* title){threadCheck();window.title=title;}
XPLM_API void XPLMSetWindowResizingLimits(XPLMWindowID,int,int,int,int){threadCheck();}
XPLM_API int XPLMHasKeyboardFocus(XPLMWindowID id){threadCheck();return focus==id;}
XPLM_API void XPLMTakeKeyboardFocus(XPLMWindowID id){threadCheck();auto old=focus;focus=id;if(old&&old!=id&&window.alive)window.params.handleKeyFunc(old,0,0,0,window.params.refcon,1);}
XPLM_API void XPLMSetGraphicsState(int,int,int,int,int,int,int){threadCheck();}
static int sounds=0,headsetSounds=0;static unsigned soundBytes=0;
XPLM_API FMOD_CHANNEL* XPLMPlayPCMOnBus(void* buffer,uint32_t size,FMOD_SOUND_FORMAT format,int hz,int channels,int loops,XPLMAudioBus bus,XPLMPCMComplete_f,void*){threadCheck();if(buffer&&size&&format==FMOD_SOUND_FORMAT_PCM16&&hz==22050&&channels==1&&loops==0&&(bus==xplm_AudioInterior||bus==xplm_AudioRadioPilot)){if(bus==xplm_AudioInterior)++sounds;else ++headsetSounds;soundBytes=size;}return nullptr;}
extern "C" __declspec(dllexport) int StubSounds(){return sounds;}
extern "C" __declspec(dllexport) int StubHeadsetSounds(){return headsetSounds;}
extern "C" __declspec(dllexport) unsigned StubSoundBytes(){return soundBytes;}
extern "C" __declspec(dllexport) void StubReset(int c,int f){sounds=0;headsetSounds=0;soundBytes=0;sdkThread=GetCurrentThreadId();collision=c;failAt=f;attempt=0;wrongThread=0;aoxPresent=0;aoxProfile=0;}
extern "C" __declspec(dllexport) void StubAoxNetwork(int present,int profile){aoxPresent=present;aoxProfile=profile;}
extern "C" __declspec(dllexport) void StubRoot(const char* p){pluginPath=p;}
extern "C" __declspec(dllexport) int StubCount(){int count=0;for(auto& e:entries)if(e.used)++count;return count;}
extern "C" __declspec(dllexport) int StubWrongThread(){return wrongThread;}
extern "C" __declspec(dllexport) int StubRead(int n,void* data,int offset,int count){return entries[n].read?entries[n].read(entries[n].context,data,offset,count):0;}
extern "C" __declspec(dllexport) void StubWrite(int n,void* data,int offset,int count){if(entries[n].write)entries[n].write(entries[n].context,data,offset,count);}
extern "C" __declspec(dllexport) int StubInt(int n){return entries[n].readInt?entries[n].readInt(entries[n].context):0;}
extern "C" __declspec(dllexport) void StubSetInt(int n,int v){if(entries[n].writeInt)entries[n].writeInt(entries[n].context,v);}
extern "C" __declspec(dllexport) void StubPump(){if(loop)loop(0,0,0,nullptr);}
extern "C" __declspec(dllexport) void StubMenu(int item){if(menuHandler)menuHandler(nullptr,reinterpret_cast<void*>(static_cast<intptr_t>(item)));}
extern "C" __declspec(dllexport) void StubDraw(){if(window.alive&&window.params.visible)window.params.drawWindowFunc(&window,window.params.refcon);}
extern "C" __declspec(dllexport) void StubMouse(int x,int y,int down){if(window.alive)window.params.handleMouseClickFunc(&window,window.params.left+x,window.params.top-y,down?xplm_MouseDown:xplm_MouseUp,window.params.refcon);}
extern "C" __declspec(dllexport) void StubKey(char c,int flags,char vk){if(window.alive)window.params.handleKeyFunc(&window,c,flags,vk,window.params.refcon,0);}
extern "C" __declspec(dllexport) void StubWindowRect(int* r){r[0]=window.params.left;r[1]=window.params.top;r[2]=window.params.right;r[3]=window.params.bottom;}
extern "C" __declspec(dllexport) void StubMonitors(int count){monitorCount=count;}
extern "C" __declspec(dllexport) void StubHide(){window.params.visible=0;}
