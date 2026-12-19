#include "Ui.h"
namespace nativebridge {
static UiRect lastRect(){return {ImGui::GetItemRectMin(),ImGui::GetItemRectMax()};}
void styleUi(){ImGui::StyleColorsDark();auto& s=ImGui::GetStyle();s.WindowPadding={18,16};s.FramePadding={9,6};s.ItemSpacing={10,9};s.FrameRounding=5;s.WindowRounding=7;s.GrabRounding=5;
 s.Colors[ImGuiCol_WindowBg]={0.075f,0.09f,0.12f,1};s.Colors[ImGuiCol_FrameBg]={0.13f,0.16f,0.21f,1};s.Colors[ImGuiCol_Button]={0.17f,0.24f,0.34f,1};s.Colors[ImGuiCol_ButtonHovered]={0.22f,0.35f,0.49f,1};s.Colors[ImGuiCol_CheckMark]={0.35f,0.72f,1,1};
}
UiActions drawUi(UiModel& m){UiActions a;
 ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
 ImGui::Begin("Native Hoppie Bridge",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoCollapse);
 ImGui::TextUnformatted("Native Hoppie Bridge");ImGui::SameLine();ImGui::TextDisabled("%s",Version);ImGui::Separator();
 ImGui::BeginDisabled(!m.settingsReady);
 if(ImGui::Checkbox("Bridge ON",&m.on))a.apply=true;m.layout.on=lastRect();ImGui::SameLine();
 ImGui::TextColored(m.worker.linked?ImVec4(0.4f,0.85f,0.6f,1):ImVec4(0.7f,0.75f,0.82f,1),"%s",m.status.c_str());
 auto& activeCode=m.provider==Provider::SayIntentions?m.sayIntentionsCode:m.code;ImGui::TextUnformatted(m.provider==Provider::SayIntentions?"SayIntentions ACARS key":"Hoppie logon code");ImGui::SetNextItemWidth(-1);
 if(ImGui::InputText("##hoppie-code",activeCode.data(),activeCode.size(),m.showCode?ImGuiInputTextFlags_None:ImGuiInputTextFlags_Password))m.codeDirty=true;
 m.layout.code=lastRect();m.codeActive=ImGui::IsItemActive();if(ImGui::IsItemDeactivatedAfterEdit()){a.apply=true;if(activeCode[0])m.showCode=false;}
 if(ImGui::Button("Copy",{85,0})){ImGui::SetClipboardText(activeCode.data());m.toast="Code copied";}m.layout.copy=lastRect();ImGui::SameLine();
 if(ImGui::Button("Paste",{85,0})){const char* pasted=ImGui::GetClipboardText();std::string value=pasted?pasted:"";auto first=value.find_first_not_of(" \r\n\t"),last=value.find_last_not_of(" \r\n\t");value=first==value.npos?"":value.substr(first,last-first+1);
  if(!value.empty()&&validCredential(value)){std::memcpy(activeCode.data(),value.c_str(),value.size()+1);m.codeDirty=true;a.apply=true;m.showCode=false;m.toast="Code pasted";}else m.toast="Clipboard does not contain a valid code";
 }m.layout.paste=lastRect();ImGui::SameLine();
 if(ImGui::Button("Clear",{85,0})){activeCode.fill(0);m.codeDirty=true;a.apply=true;m.toast="Code cleared";}m.layout.clear=lastRect();ImGui::SameLine();if(ImGui::Checkbox("Show code",&m.showCode))a.apply=true;
 // Service and "Follow AOX" share one row so the window keeps its height.
 const bool followingAox=aox::following(m.followAox,m.aoxDetected,m.aoxProfile);
 ImGui::BeginDisabled(followingAox);int service=static_cast<int>(m.provider);ImGui::SetNextItemWidth(190);if(ImGui::Combo("Service",&service,"Hoppie\0SayIntentions.AI\0")){m.provider=static_cast<Provider>(service);m.codeActive=false;a.apply=true;}m.layout.service=lastRect();ImGui::EndDisabled();
 ImGui::SameLine();std::string followLabel=followingAox?std::string("Following AOX (")+aox::networkName(m.aoxProfile)+")###follow-aox":std::string("Follow AOX network###follow-aox");
 if(followingAox)ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.4f,0.85f,0.6f,1));if(ImGui::Checkbox(followLabel.c_str(),&m.followAox))a.apply=true;if(followingAox)ImGui::PopStyleColor();m.layout.followAox=lastRect();
 if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",!m.followAox?"Off: you choose the service. Turn on to match the ACARS network selected in AeroOpsX.":followingAox?"The service follows the ACARS network selected in AeroOpsX. Turn off to choose it yourself.":m.aoxDetected?"AeroOpsX has no ACARS network selected yet. The service stays as chosen here.":"AeroOpsX was not detected. The service stays as chosen here.");
 if(ImGui::Checkbox("Chime on new message",&m.chime))a.apply=true;m.layout.chime=lastRect();if(ImGui::IsItemHovered())ImGui::SetTooltip("Turn off if the aircraft has its own message bell.");
 ImGui::SameLine();if(ImGui::Button("Chime options..."))ImGui::OpenPopup("chime-options");m.layout.chimeOptions=lastRect();
 if(ImGui::BeginPopup("chime-options")){ImGui::BeginDisabled(!m.chime);ImGui::SetNextItemWidth(200);if(ImGui::Combo("Output",&m.chimeOutput,"Cockpit speaker\0Headset\0Speaker and headset\0"))a.apply=true;
  ImGui::SetNextItemWidth(200);ImGui::SliderInt("Volume",&m.chimeVolume,10,200,"%d%%",ImGuiSliderFlags_AlwaysClamp);m.layout.chimeVolume=lastRect();m.volumeActive=ImGui::IsItemActive();if(ImGui::IsItemDeactivatedAfterEdit())a.apply=true;
  if(ImGui::Button("Test chime"))a.testChime=true;ImGui::EndDisabled();ImGui::TextDisabled("Headset uses X-Plane's radio output device.");ImGui::EndPopup();}
 ImGui::TextDisabled("Aircraft identity is detected automatically.");ImGui::EndDisabled();
 ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));ImGui::TextWrapped("Settings save when you finish editing. ON is restored next start.");ImGui::TextWrapped("The code is saved as plain text in the plugin folder.");ImGui::PopStyleColor();
 if(!m.error.empty())ImGui::TextWrapped("%s",m.error.c_str());if(!m.toast.empty())ImGui::TextDisabled("%s",m.toast.c_str());
 bool diagnostics=ImGui::CollapsingHeader("Diagnostics");m.layout.diagnostics=lastRect();
 if(diagnostics){if(ImGui::Button("Export diagnostics"))a.exportDiagnostic=true;m.layout.exportButton=lastRect();ImGui::SameLine();if(ImGui::Button("Retry connection"))a.retry=true;
  ImGui::TextWrapped("%s",m.details.c_str());
  if(!m.exportPath.empty()){ImGui::TextWrapped("Saved: %s",m.exportPath.c_str());if(ImGui::Button("Copy report path"))ImGui::SetClipboardText(m.exportPath.c_str());}
  if(ImGui::Button("Clear unsent draft"))a.clearDraft=true;
  if(!m.held.empty()){ImGui::Separator();ImGui::TextWrapped("Held requests are not retransmitted automatically. Archiving does not resend them; later queued requests may then proceed.");
   for(const auto& held:m.held){ImGui::PushID(static_cast<int>(held.id));ImGui::Text("%llu  %s > %s  %s",static_cast<unsigned long long>(held.id),held.from.c_str(),held.to.c_str(),held.type.c_str());ImGui::SameLine();if(ImGui::SmallButton("Archive without resending"))a.archiveId=held.id;ImGui::PopID();}}
 }
 ImGui::End();return a;
}
}
