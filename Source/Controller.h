#pragma once
#include "Adapter.h"
#include "SettingsService.h"
#include <functional>
namespace nativebridge {
class Controller {std::string aoxNetwork_;
 using LegacyFactory=std::function<std::unique_ptr<Transport>(const std::string&)>; using Factory=std::function<std::unique_ptr<Transport>(const Settings&)>;
 std::filesystem::path root_;Factory factory_;std::chrono::milliseconds spacing_;SettingsService settingsService_;Settings settings_;bool loaded_=false,loadFailed_=false,sessionStarted_=false,suspended_=false,stopping_=false;
 std::optional<Settings> submitted_;std::uint64_t saveSequence_=0;std::unique_ptr<Worker> worker_;Adapter adapter_;
 bool aircraftProvided_=false;std::string detectedCallsign_;Provider runningProvider_=Provider::Hoppie;std::string runningCallsign_,runningCode_,reason_="Loading settings",actionError_;WorkerStatus lastState_;std::optional<std::future<std::uint64_t>> archive_;
 void stopWorker(){fields.ready=0;if(worker_){worker_->requestStop();stopping_=true;}}
public:
 AdapterFields fields;
 bool clientAvailable()const{return loaded_&&!loadFailed_&&!worker_&&!settings_.on&&!suspended_&&fields.legacy.empty()&&fields.packet.empty();}
 Controller(std::filesystem::path root,LegacyFactory factory,std::chrono::milliseconds spacing=std::chrono::seconds(5)):Controller(std::move(root),Factory([factory=std::move(factory)](const Settings& s){return factory(s.activeCode());}),spacing){} Controller(std::filesystem::path root,Factory factory,std::chrono::milliseconds spacing=std::chrono::seconds(5)):root_(std::move(root)),factory_(std::move(factory)),spacing_(spacing),settingsService_(root_){}
 ~Controller(){stopWorker();worker_.reset();adapter_.stop(fields);}
 const Settings& settings()const{return settings_;}bool loaded()const{return loaded_;}bool settingsWritable()const{return loaded_&&!loadFailed_;}const std::string& reason()const{return reason_;}const std::string& actionError()const{return actionError_;}
 SettingsView settingsView(){return settingsService_.view();}
 WorkerStatus status(){auto state=worker_?worker_->status():lastState_;if(!worker_){state.reason="STOPPED";state.ready=false;}if(!worker_||!state.ready||worker_->finished()||!settings_.on||suspended_||stopping_)state.linked=false;return state;}
 std::vector<HeldMessage> held(){return worker_?worker_->held():std::vector<HeldMessage>{};}
 void aircraftCallsign(std::string value){value=callsignToken(std::move(value));detectedCallsign_=token(value)?std::move(value):std::string();}
 void suspended(bool value){suspended_=value;if(value){stopWorker();aircraftProvided_=false;detectedCallsign_.clear();fields.sendCallsign.clear();settings_.callsign.clear();}}
 bool apply(Settings next){
  if(!settingsWritable())return false;
  next.callsign=callsignToken(next.callsign);next.code=trim(next.code);next.sayIntentionsCode=trim(next.sayIntentionsCode);
  if(!next.on){stopWorker();if(!validCredential(next.code))next.code=settings_.code;if(!validCredential(next.sayIntentionsCode))next.sayIntentionsCode=settings_.sayIntentionsCode;if(!validSettings(next)){next=settings_;next.on=false;}}
  if(!validSettings(next)){reason_="Check the service credential and settings";return false;}
  if(next.provider!=settings_.provider){stopWorker();clearDraft();adapter_.stop(fields);lastState_=WorkerStatus{};actionError_.clear();}settings_=std::move(next);if(worker_&&(!settings_.on||(settings_.activeCode()!=runningCode_||settings_.provider!=runningProvider_)||settings_.callsign!=runningCallsign_))stopWorker();
  auto view=settingsService_.view();if(!submitted_||*submitted_!=settings_||!view.ok||(saveSequence_&&view.failedSequence==saveSequence_)){auto sequence=settingsService_.save(settings_);if(!sequence){submitted_.reset();reason_="Settings could not be saved";return false;}saveSequence_=sequence;submitted_=settings_;}return true;
 }
 void retryLink(){if(worker_&&!stopping_){auto request=worker_->requestLink();(void)request;}}
 void clearDraft(){fields.legacy.clear();fields.to.clear();fields.type.clear();fields.packet.clear();fields.outboundContext.clear();++fields.generation;}
 void archiveHeld(std::uint64_t id){if(worker_&&!archive_)archive_=worker_->archiveHeld(id);}
 std::string diagnostic(const std::string& imguiVersion){
  const auto state=status();const auto view=settingsService_.view();std::ostringstream out;
  out<<"Native Hoppie Bridge "<<Version<<"\nImGui: "<<imguiVersion<<"\nProvider: "<<providerName(settings_.provider)<<"\nFollow AOX network: "<<(settings_.followAox?"ON":"OFF")<<"\nAOX network: "<<(aoxNetwork_.empty()?"not detected":aoxNetwork_)<<"\nEndpoint: "<<providerEndpoint(settings_.provider)<<"\nAdapter status: "<<adapter_.reason()<<"\nOutbound field generation: "<<fields.generation<<"\nOutbound draft present: "<<(!fields.legacy.empty()||!fields.packet.empty())<<"\nProvider transition: "<<stopping_<<"\nSaved preference ON: "<<view.settings.on<<"\nRequested ON: "<<settings_.on<<"\nSettings loaded: "<<view.ok<<"\nMessage chime: "<<(settings_.chime?"ON":"OFF")<<"\nChime output: "<<(settings_.chimeOutput==1?"Headset":settings_.chimeOutput==2?"Speaker and headset":"Cockpit speaker")<<"\nChime volume: "<<settings_.chimeVolume<<"%"<<"\nNew message alerts this session: "<<fields.arrivals<<"\nCode configured: "<<!settings_.activeCode().empty()<<"\nCode display: hidden when the window opens (Show code reveals it until restart)\nCode storage: plain text (never shown or exported in diagnostics)\nCallsign: "<<settings_.callsign<<"\nStatus: "<<reason_<<"\nWorker reason: "<<state.reason<<"\nLast transport type: "<<state.lastTransportType<<"\nLast transport result: "<<state.lastTransportReason<<"\nSession provider: "<<(sessionStarted_?providerName(runningProvider_):"NONE")<<"\nSession endpoint: "<<(sessionStarted_?providerEndpoint(runningProvider_):"NONE")<<"\nSession callsign: "<<runningCallsign_<<"\nSettings error: "<<view.error<<"\nDiagnostic export error: "<<view.diagnosticError<<"\nAction error: "<<actionError_<<"\nConnected: "<<state.linked<<"\nPending: "<<state.pending<<"\nUncertain: "<<state.uncertain<<"\nInbox: "<<state.inbox<<"\nPing attempts: "<<state.pingAttempts<<"\nPoll attempts: "<<state.pollAttempts<<"\nMessage attempts: "<<state.outboundAttempts<<"\nMessages accepted (not CDU receipt): "<<state.outboundAccepted<<"\nServer accepted (not CDU receipt): "<<state.accepted<<"\nUncertain receive gaps: "<<state.receiveGaps<<"\nTransport: HTTPS / ACARS and CPDLC\nEncryption: NONE\n";
  return out.str();
 }
 // What the plugin last read from AeroOpsX/acars/network_profile, for diagnostics only.
 void aoxNetwork(std::string value){aoxNetwork_=std::move(value);}
 bool exportDiagnostic(const std::string& imguiVersion){return settingsService_.exportDiagnostic(diagnostic(imguiVersion));}
 void tick(){
  auto view=settingsService_.view();if(!loaded_){if(!view.loaded)return;loaded_=true;settings_=view.settings;settings_.callsign.clear();if(view.ok){submitted_=view.settings;apply(settings_);}else{loadFailed_=true;reason_="Settings recovery required: "+view.error;}}if(loadFailed_){fields.ready=0;fields.callsign.clear();return;}
  fields.sendCallsign=callsignToken(fields.sendCallsign);
  if(token(fields.sendCallsign))aircraftProvided_=true;
  const auto identity=token(fields.sendCallsign)?fields.sendCallsign:aircraftProvided_?settings_.callsign:detectedCallsign_;
  if(identity!=settings_.callsign){auto next=settings_;next.callsign=identity;apply(std::move(next));}
  fields.callsign=settings_.callsign;
  if(worker_&&(!settings_.on||suspended_||runningCallsign_!=settings_.callsign||(runningCode_!=settings_.activeCode()||runningProvider_!=settings_.provider)))stopWorker();
  if(stopping_){const bool sameAccount=runningProvider_==settings_.provider&&runningCode_==settings_.activeCode();const bool replacementDraft=sameAccount&&settings_.on&&!suspended_&&!fields.outboundContext.empty()&&fields.outboundContext==settings_.callsign;if(!replacementDraft)clearDraft();}if(stopping_&&worker_&&worker_->finished()){lastState_=worker_->status();worker_.reset();adapter_.stop(fields);stopping_=false;archive_.reset();}
  if(archive_&&archive_->wait_for(std::chrono::milliseconds(0))==std::future_status::ready){if(archive_->get())actionError_.clear();else actionError_="Held message could not be archived";archive_.reset();}
  view=settingsService_.view();
  if(!settings_.on){reason_=view.error.empty()?"OFF":view.error;return;}
  if(suspended_){reason_="Waiting for aircraft";return;}
  if(settings_.activeCode().empty()){reason_=settings_.provider==Provider::Hoppie?"Enter your Hoppie code":"Enter your SayIntentions ACARS key";return;}
  if(!token(settings_.callsign)){reason_="ON - waiting for aircraft identity (automatic)";return;}
  if(stopping_){reason_="Reconnecting";return;}
  if(!worker_){
   if(!view.ok||(saveSequence_&&view.savedSequence<saveSequence_)||view.settings!=settings_){reason_=view.error.empty()?"Saving settings":view.error;return;}
   runningCallsign_=settings_.callsign;runningCode_=settings_.activeCode();runningProvider_=settings_.provider;lastState_=WorkerStatus{};adapter_.start(runningCallsign_);
   worker_=std::make_unique<Worker>(providerStore(root_,runningProvider_),factory_(settings_),spacing_,runningCallsign_,true,true,true);sessionStarted_=true;
  }
  adapter_.pump(*worker_,fields);auto state=worker_->status();
  reason_=!state.ready?state.reason:state.linked?"Connected":state.reason=="REQUEST_IN_FLIGHT"?"Connecting":"Waiting for connection";
  if(!view.error.empty())reason_=view.error;
 }
};
}
