#pragma once
#include "Controller.h"
#include "AoxNetwork.h"
#include "imgui.h"
#include <array>
#include <cstring>
namespace nativebridge {
struct UiRect {ImVec2 min{},max{};ImVec2 center()const{return {(min.x+max.x)/2,(min.y+max.y)/2};}};
struct UiLayout {UiRect on,code,copy,paste,clear,service,followAox,chime,chimeOptions,chimeVolume,diagnostics,exportButton;};
struct UiModel {
 int chimeOutput=0,chimeVolume=100;bool volumeActive=false,initialized=false,on=false,showCode=true,chime=true,codeDirty=false,codeActive=false,settingsReady=false,followAox=true,aoxDetected=false;int aoxProfile=0;
 Provider provider=Provider::Hoppie;std::array<char,257> code{},sayIntentionsCode{};std::string status,error,exportPath,toast,details;WorkerStatus worker;std::vector<HeldMessage> held;UiLayout layout;
 // The key is always hidden when the window opens; "Show code" only reveals it for this session.
 void sync(const Settings& s){if(!initialized){on=s.on;showCode=false;initialized=true;}
  on=s.on;chime=s.chime;followAox=s.followAox;chimeOutput=s.chimeOutput;if(!volumeActive)chimeVolume=s.chimeVolume;if(!codeDirty&&!codeActive){provider=s.provider;std::memcpy(code.data(),s.code.c_str(),s.code.size()+1);std::memcpy(sayIntentionsCode.data(),s.sayIntentionsCode.c_str(),s.sayIntentionsCode.size()+1);}}
 Settings collect(Settings base)const{base.on=on;base.showCode=showCode;base.chime=chime;base.followAox=followAox;base.chimeOutput=chimeOutput;base.chimeVolume=chimeVolume;base.code=code.data();base.provider=provider;base.sayIntentionsCode=sayIntentionsCode.data();return base;}
};
struct UiActions {bool testChime=false,apply=false,exportDiagnostic=false,retry=false,clearDraft=false;std::uint64_t archiveId=0;};
UiActions drawUi(UiModel& model);
void styleUi();
}
