#include "Controller.h"
#include "ClientSession.h"
#include "HttpsTransport.h"
#include "GuiBackend.h"
#include "Ui.h"
#include "AoxNetwork.h"
#include "XPLMPlugin.h"
#include "XPLMDataAccess.h"
#include "XPLMUtilities.h"
#include "XPLMProcessing.h"
#include "XPLMMenus.h"
#include "XPLMSound.h"
#include <cmath>
#include <map>
#include <cstring>
namespace {
using namespace nativebridge;
ClientSession client;std::filesystem::path clientRoot;
std::unique_ptr<Controller> app;std::unique_ptr<GuiWindow> gui;UiModel ui;
std::string bridgeVersion=Version,bridgeStatus="Loading settings",transport="Native HTTPS / ACARS and CPDLC",compatibility="HoppieBridge interface",diagnostics;
struct Field {const char* name;std::string* text=nullptr;int* number=nullptr;bool writable=false;size_t limit=16384;XPLMDataRef ref=nullptr;};std::vector<Field> fields;
// Incoming-message chime: a short synthesized two-tone, played on X-Plane's
// interior bus so it follows the simulator's cockpit volume. Optional per settings.
int messageAlerts=0;std::uint64_t lastArrivals=0;
// One buffer per volume level, kept for the plugin's lifetime because X-Plane
// plays from the buffer asynchronously. Volume is applied to the samples.
const std::vector<std::int16_t>& chimeSamples(int volume){static std::map<int,std::vector<std::int16_t>> cache;volume=std::clamp(volume,10,200);auto& out=cache[volume];if(!out.empty())return out;
 constexpr int rate=22050;const double gain=9000.0*volume/100.0;const struct {double hz,seconds;} tones[]={{1318.5,0.32},{1046.5,0.55}};
 for(auto tone:tones){const int n=int(rate*tone.seconds);for(int i=0;i<n;++i){const double t=double(i)/rate,attack=std::min(1.0,t/0.006),decay=std::exp(-t*5.5);
  out.push_back(std::int16_t(std::clamp(gain*attack*decay*(std::sin(6.283185307179586*tone.hz*t)+0.25*std::sin(6.283185307179586*2*tone.hz*t)),-32767.0,32767.0)));}}
 return out;}
// Speaker = interior (cockpit) bus. Headset = the pilot radio bus ("Pilot's own speech"),
// which the SDK places in the radio bank that uses a dedicated headset device when one is
// selected, and which does not depend on COM radio selection.
void playChime(int output,int volume){auto& s=chimeSamples(volume);auto play=[&](XPLMAudioBus bus){XPLMPlayPCMOnBus(const_cast<std::int16_t*>(s.data()),std::uint32_t(s.size()*sizeof(std::int16_t)),FMOD_SOUND_FORMAT_PCM16,22050,1,0,bus,nullptr,nullptr);};
 if(output!=1)play(xplm_AudioInterior);if(output!=0)play(xplm_AudioRadioPilot);}
void messageAlert(){if(!app)return;const auto arrivals=app->fields.arrivals;if(arrivals==lastArrivals)return;lastArrivals=arrivals;++messageAlerts;if(app->settings().chime)playChime(app->settings().chimeOutput,app->settings().chimeVolume);}
// Follow AOX: read the ACARS network AeroOpsX publishes and switch the Service to match.
// AOX may load after the bridge, so a missing DataRef is looked up again every ~5 s.
XPLMDataRef aoxRef=nullptr;int aoxLookup=25;bool aoxDetected=false;int aoxProfile=0;aox::Follower aoxFollower;
void followAox(){
 if(aoxRef&&!XPLMIsDataRefGood(aoxRef))aoxRef=nullptr;
 if(!aoxRef&&++aoxLookup>=25){aoxLookup=0;auto ref=XPLMFindDataRef(aox::NetworkDataRef);if(ref&&(XPLMGetDataRefTypes(ref)&xplmType_Int))aoxRef=ref;}
 aoxDetected=aoxRef!=nullptr;aoxProfile=aoxDetected?XPLMGetDatai(aoxRef):0;
 if(aox::providerFor(aoxProfile))app->aoxNetwork(aox::networkName(aoxProfile));else app->aoxNetwork(aoxDetected?"no network selected":"");
 auto settings=app->settings();
 if(auto target=aoxFollower.want(settings.followAox,aoxDetected,aoxProfile,settings.provider,app->settingsWritable()&&!ui.codeDirty&&!ui.codeActive)){settings.provider=*target;if(!app->apply(settings))aoxFollower.failed();}
}
XPLMMenuID menu=nullptr;int menuIndex=-1,toggleIndex=-1;bool loopRegistered=false;
int readBytes(void* p,void* out,int offset,int count){auto& s=*static_cast<Field*>(p)->text;if(!out)return int(s.size());if(offset<0||count<0||size_t(offset)>=s.size())return 0;auto n=std::min(size_t(count),s.size()-size_t(offset));std::memcpy(out,s.data()+offset,n);return int(n);}
void writeBytes(void* p,void* in,int offset,int count){try{
 if(client.active())return;
 auto& field=*static_cast<Field*>(p);if((!in&&count>0)||offset<0||count<0||size_t(offset)>field.limit||size_t(count)>field.limit-size_t(offset)){bridgeStatus="Input too long";return;}
 auto& s=*field.text;if(size_t(offset)>s.size())return;auto next=offset? s:std::string();next.resize(size_t(offset)+size_t(count));if(count)std::memcpy(next.data()+offset,in,size_t(count));if(!next.empty()&&next.back()=='\0')next.pop_back();auto& f=app->fields;
 if(field.text==&f.sendCallsign||field.text==&f.to)next=callsignToken(next);else if(field.text==&f.type)next=typeToken(next);
 bool changed=next!=s;if(changed)s=std::move(next);
 if((field.text==&f.packet||field.text==&f.legacy)&&count>0){auto context=f.sendCallsign.empty()?app->settings().callsign:f.sendCallsign;if(context!=f.outboundContext){f.outboundContext=context;changed=true;}}
 if(changed&&field.text!=&f.sendCallsign)++f.generation;
 }catch(...){bridgeStatus="Input could not be read";}}
int readInt(void* p){return *static_cast<Field*>(p)->number;}void writeInt(void* p,int n){if(client.active())return;*static_cast<Field*>(p)->number=n?1:0;}
void saveDraft(){if(!app||!app->loaded()||!ui.initialized)return;if(ui.codeDirty&&app->apply(ui.collect(app->settings()))){ui.codeDirty=false;}}
void render(){
 ui.settingsReady=!client.active()&&app->settingsWritable();if(ui.settingsReady)ui.sync(app->settings());ui.status=client.active()?"UniversalCDU client session - control from CDU":app->reason();ui.worker=client.active()?client.status():app->status();auto view=app->settingsView();ui.error=view.error;if(!view.diagnosticError.empty()){if(!ui.error.empty())ui.error+="; ";ui.error+=view.diagnosticError;}if(!app->actionError().empty()){if(!ui.error.empty())ui.error+="; ";ui.error+=app->actionError();}ui.exportPath=view.exportPath;ui.details=app->diagnostic(IMGUI_VERSION);ui.held=app->held();ui.aoxDetected=aoxDetected;ui.aoxProfile=aoxProfile;
 auto action=drawUi(ui);gui->textActive(ui.codeActive);
 if(client.active())return;
 if(action.apply){if(app->apply(ui.collect(app->settings()))){ui.codeDirty=false;}else ui.toast="Please check the selected service credential";}
 if(action.testChime)playChime(ui.chimeOutput,ui.chimeVolume);
 if(action.exportDiagnostic){ui.toast=app->exportDiagnostic(IMGUI_VERSION)?"Saving diagnostic report":"Could not queue diagnostic report";}
 if(action.retry)app->retryLink();if(action.clearDraft)app->clearDraft();if(action.archiveId)app->archiveHeld(action.archiveId);
}
void show(){if(!app)return;if(!gui){auto bounds=app->settings();gui=std::make_unique<GuiWindow>(bounds,render,[](int left,int top,int width,int height){if(!app||!app->loaded())return;auto settings=app->settings();settings.left=left;settings.top=top;settings.width=width;settings.height=height;app->apply(settings);});}else gui->show();}
void menuHandler(void*,void* item){try{switch(reinterpret_cast<intptr_t>(item)){case 1:show();break;case 2:if(!client.active()&&app&&app->settingsWritable()){auto s=app->settings();s.on=!s.on;app->apply(s);}break;case 3:if(app)app->exportDiagnostic(IMGUI_VERSION);break;default:break;}}catch(...){bridgeStatus="Menu action failed";}}
float pump(float,float,int,void*){try{client.tick();if(client.active()){bridgeStatus="UniversalCDU exclusive client";diagnostics="Client lease active; legacy writes disabled; "+client.status().reason;}if(app&&!client.active()){char flightId[9]{};auto ref=XPLMFindDataRef("sim/cockpit2/radios/actuators/flight_id");if(ref)XPLMGetDatab(ref,flightId,0,8);app->aircraftCallsign(flightId);app->tick();followAox();messageAlert();bridgeStatus=app->reason();diagnostics=app->diagnostic(IMGUI_VERSION);if(menu&&toggleIndex>=0)XPLMCheckMenuItem(menu,toggleIndex,app->settings().on?xplm_Menu_Checked:xplm_Menu_Unchecked);}if(gui){gui->poll();if(!XPLMGetWindowIsVisible(gui->nativeWindow())){saveDraft();ui.codeActive=false;}}}catch(...){bridgeStatus="Bridge processing error";if(app)app->suspended(true);}return 0.2f;}
void cleanup(){client.shutdown();saveDraft();if(loopRegistered){XPLMUnregisterFlightLoopCallback(pump,nullptr);loopRegistered=false;}gui.reset();for(auto& f:fields)if(f.ref)XPLMUnregisterDataAccessor(f.ref);fields.clear();app.reset();if(menu){XPLMDestroyMenu(menu);menu=nullptr;}if(menuIndex>=0){XPLMRemoveMenuItem(XPLMFindPluginsMenu(),menuIndex);menuIndex=-1;}toggleIndex=-1;ui=UiModel{};messageAlerts=0;lastArrivals=0;aoxRef=nullptr;aoxLookup=25;aoxDetected=false;aoxProfile=0;aoxFollower=aox::Follower{};}
void define(){auto& v=app->fields;fields={
 {"aoxbridge/version",&bridgeVersion},{"aoxbridge/status",&bridgeStatus},{"aoxbridge/transport",&transport},{"aoxbridge/aircraft_adapter",&compatibility},
 {"hoppiebridge/send_queue",&v.legacy,nullptr,true},
 {"hoppiebridge/send_message_to",&v.to,nullptr,true,24},{"hoppiebridge/send_message_type",&v.type,nullptr,true,24},{"hoppiebridge/send_message_packet",&v.packet,nullptr,true,4096},
 {"hoppiebridge/send_callsign",&v.sendCallsign,nullptr,true,24},{"hoppiebridge/callsign",&v.callsign},
 {"hoppiebridge/poll_queue",&v.inbox},{"hoppiebridge/poll_message_origin",&v.origin},{"hoppiebridge/poll_message_from",&v.from},{"hoppiebridge/poll_message_type",&v.inType},{"hoppiebridge/poll_message_packet",&v.inPacket},
 {"hoppiebridge/poll_queue_clear",nullptr,&v.clear,true},{"hoppiebridge/poll_frequency_fast",nullptr,&v.fast,true},{"hoppiebridge/comm_ready",nullptr,&v.ready,false},{"aoxbridge/diagnostics",&diagnostics},{"aoxbridge/message_alert",nullptr,&messageAlerts,false}};}
}
PLUGIN_API int XPluginStart(char* name,char* signature,char* description){try{
 std::strcpy(name,(std::string("Native Hoppie Bridge ")+Version).c_str());std::strcpy(signature,"org.aeroopsx.nativehoppiebridge");std::strcpy(description,"Portable native HoppieBridge for ACARS and CPDLC, with saved settings and ImGui.");
 const char* names[]={"aoxbridge/version","aoxbridge/status","aoxbridge/transport","aoxbridge/aircraft_adapter","aoxbridge/diagnostics","hoppiebridge/send_queue","hoppiebridge/send_message_to","hoppiebridge/send_message_type","hoppiebridge/send_message_packet","hoppiebridge/send_callsign","hoppiebridge/callsign","hoppiebridge/poll_queue","hoppiebridge/poll_message_origin","hoppiebridge/poll_message_from","hoppiebridge/poll_message_type","hoppiebridge/poll_message_packet","hoppiebridge/poll_queue_clear","hoppiebridge/poll_frequency_fast","hoppiebridge/comm_ready","aoxbridge/message_alert"};
 for(auto n:names)if(XPLMFindDataRef(n)){XPLMDebugString("[NativeHoppieBridge] Another bridge owns this interface.\n");return 0;}
 char file[2048]{};XPLMGetPluginInfo(XPLMGetMyID(),nullptr,file,nullptr,nullptr);auto root=bridgeDataRoot(file);
 clientRoot=root/L"UniversalClient";
 app=std::make_unique<Controller>(root,[](const Settings& settings){return std::make_unique<HttpsTransport>(settings.activeCode(),true,settings.provider);});define();
 for(auto& f:fields){f.ref=XPLMRegisterDataAccessor(f.name,f.text?xplmType_Data:xplmType_Int,f.writable,f.number?readInt:nullptr,f.number&&f.writable?writeInt:nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,f.text?readBytes:nullptr,f.text&&f.writable?writeBytes:nullptr,&f,&f);if(!f.ref){cleanup();return 0;}}
 menuIndex=XPLMAppendMenuItem(XPLMFindPluginsMenu(),"Native Hoppie Bridge",nullptr,0);if(menuIndex<0)throw std::runtime_error("MENU_FAILED");menu=XPLMCreateMenu("Native Hoppie Bridge",XPLMFindPluginsMenu(),menuIndex,menuHandler,nullptr);if(!menu)throw std::runtime_error("MENU_FAILED");
 XPLMAppendMenuItem(menu,"Open bridge",reinterpret_cast<void*>(1),0);toggleIndex=XPLMAppendMenuItem(menu,"Bridge ON",reinterpret_cast<void*>(2),0);XPLMAppendMenuItem(menu,"Export diagnostics",reinterpret_cast<void*>(3),0);
 XPLMRegisterFlightLoopCallback(pump,0.2f,nullptr);loopRegistered=true;XPLMDebugString("[NativeHoppieBridge] Native ImGui bridge loaded; saved ON/OFF preference will be restored.\n");return 1;
 }catch(...){cleanup();return 0;}}
PLUGIN_API void XPluginStop(){cleanup();}PLUGIN_API int XPluginEnable(){if(app)app->suspended(false);return 1;}PLUGIN_API void XPluginDisable(){client.stop();if(app)app->suspended(true);}
PLUGIN_API void XPluginReceiveMessage(XPLMPluginID sender,int message,void* parameter){
 if(message==ucdu_bridge::message&&parameter&&app){try{client.handle(sender,*static_cast<ucdu_bridge::Request*>(parameter),app->clientAvailable(),clientRoot,[](const std::string& code){return std::make_unique<HttpsTransport>(code,true,Provider::Hoppie);});}catch(...){static_cast<ucdu_bridge::Request*>(parameter)->code=ucdu_bridge::Unknown;client.stop();}return;}
 if(sender!=XPLM_PLUGIN_XPLANE||!app||reinterpret_cast<intptr_t>(parameter)!=0)return;
 if(message==XPLM_MSG_PLANE_UNLOADED){client.stop();app->suspended(true);}
 else if(message==XPLM_MSG_PLANE_LOADED){client.stop();app->suspended(false);}}
