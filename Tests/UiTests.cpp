#include "../Source/Ui.h"
#include <iostream>
#include <source_location>
using namespace nativebridge;
static std::string clipboard;
const char* getClipboard(ImGuiContext*){return clipboard.c_str();}void setClipboard(ImGuiContext*,const char* s){clipboard=s;}
int main(){unsigned checks=0;auto check=[&](bool ok,std::source_location l=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("UI check "+std::to_string(checks)+" line "+std::to_string(l.line()));};try{
 auto context=ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.DisplaySize={640,430};io.DeltaTime=1.0f/60;ImFontConfig font;font.SizePixels=16;io.Fonts->AddFontDefault(&font);unsigned char* pixels=nullptr;int width=0,height=0;io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);io.Fonts->SetTexID(1);
 auto& platform=ImGui::GetPlatformIO();platform.Platform_GetClipboardTextFn=getClipboard;platform.Platform_SetClipboardTextFn=setClipboard;styleUi();
 UiModel model;Settings settings;settings.code="SYNTHETIC_ABC";settings.callsign="TEST123";model.sync(settings);model.settingsReady=true;model.status="OFF";
 auto frame=[&]{ImGui::NewFrame();auto a=drawUi(model);ImGui::Render();return a;};
 auto click=[&](UiRect rect){auto p=rect.center();io.AddMousePosEvent(p.x,p.y);io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);return frame();};
 auto shortcut=[&](ImGuiKey key){io.AddKeyEvent(ImGuiMod_Ctrl,true);frame();io.AddKeyEvent(key,true);frame();io.AddKeyEvent(key,false);frame();io.AddKeyEvent(ImGuiMod_Ctrl,false);return frame();};
 frame();frame();check(std::string(ImGui::GetVersion())=="1.93.0");check(model.layout.on.max.x>model.layout.on.min.x);check(pixels&&width>0&&height>0);
 click(model.layout.copy);check(clipboard==settings.code);
 clipboard="  PasteCase_Code123\r\n";auto a=click(model.layout.paste);check(a.apply);check(std::string(model.code.data())=="PasteCase_Code123");
 a=click(model.layout.clear);check(a.apply);check(model.code[0]==0);
 clipboard=std::string(257,'X');click(model.layout.paste);check(model.code[0]==0);check(model.toast=="Clipboard does not contain a valid code");
 check(!model.showCode);model.showCode=true;clipboard="CTRL_V_CODE";click(model.layout.code);shortcut(ImGuiKey_A);shortcut(ImGuiKey_V);check(std::string(model.code.data())==clipboard);
 shortcut(ImGuiKey_A);clipboard="";shortcut(ImGuiKey_C);check(clipboard=="CTRL_V_CODE");
 shortcut(ImGuiKey_A);io.AddInputCharactersUTF8("INSERTED_CODE");frame();check(std::string(model.code.data())=="INSERTED_CODE");
 shortcut(ImGuiKey_A);io.AddKeyEvent(ImGuiKey_Delete,true);frame();io.AddKeyEvent(ImGuiKey_Delete,false);frame();check(model.code[0]==0);
 a=click(model.layout.on);check(a.apply);check(model.on);
 clipboard="VISIBLE_COPY";click(model.layout.paste);model.showCode=false;frame();clipboard.clear();click(model.layout.copy);check(clipboard=="VISIBLE_COPY");
 auto before=model.on;click(model.layout.diagnostics);check(model.on==before);check(model.layout.exportButton.max.x>model.layout.exportButton.min.x);a=click(model.layout.exportButton);check(a.exportDiagnostic);
 model.provider=Provider::SayIntentions;std::memcpy(model.sayIntentionsCode.data(),"SI_UI_SYNTHETIC",sizeof("SI_UI_SYNTHETIC"));frame();clipboard.clear();click(model.layout.copy);check(clipboard=="SI_UI_SYNTHETIC");auto hoppieBefore=std::string(model.code.data());clipboard="SI_PASTED";a=click(model.layout.paste);check(a.apply);check(std::string(model.sayIntentionsCode.data())=="SI_PASTED");check(std::string(model.code.data())==hoppieBefore);auto collected=model.collect(settings);check(collected.provider==Provider::SayIntentions);check(collected.activeCode()=="SI_PASTED");click(model.layout.clear);check(model.sayIntentionsCode[0]==0);check(std::string(model.code.data())==hoppieBefore); check(ImGui::GetDrawData()->TotalVtxCount>0);
 // A saved "Show code" preference never reveals the key when the window opens.
 {Settings shown;shown.code="SYNTHETIC_HIDDEN";shown.showCode=true;UiModel fresh;fresh.sync(shown);check(!fresh.showCode);fresh.showCode=true;fresh.sync(shown);check(fresh.showCode);fresh.sync(Settings{});check(fresh.showCode);}
 // Typing a key hides it once editing finishes; an empty field does not hide.
 {Settings s;model=UiModel{};model.sync(s);model.settingsReady=true;model.showCode=true;frame();click(model.layout.code);io.AddInputCharactersUTF8("TYPED_KEY");frame();check(model.showCode);
  auto away=model.layout.on.center();io.AddMousePosEvent(away.x+300,away.y);io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();check(!model.showCode);check(std::string(model.code.data())=="TYPED_KEY");}
 // Chime volume: the plugin re-syncs the model from saved settings every frame; dragging
 // the slider must still change the value and request a save on release.
 {Settings saved;saved.code="SYNTHETIC_ABC";model=UiModel{};model.sync(saved);model.settingsReady=true;model.status="OFF";bool applied=false;
  auto synced=[&]{model.sync(saved);auto r=frame();if(r.apply){applied=true;saved=model.collect(saved);}return r;};
  synced();auto o=model.layout.chimeOptions.center();io.AddMousePosEvent(o.x,o.y);io.AddMouseButtonEvent(0,true);synced();io.AddMouseButtonEvent(0,false);synced();synced();
  auto v=model.layout.chimeVolume;check(v.max.x>v.min.x);float y=(v.min.y+v.max.y)/2;
  io.AddMousePosEvent(v.min.x+4,y);synced();io.AddMouseButtonEvent(0,true);synced();for(int i=1;i<=8;++i){io.AddMousePosEvent(v.min.x+4+(v.max.x-v.min.x-8)*i/8.0f,y);synced();}
  check(model.chimeVolume>150);io.AddMouseButtonEvent(0,false);synced();synced();check(applied);check(saved.chimeVolume>150);check(model.chimeVolume==saved.chimeVolume);check(!model.volumeActive);}
 ImGui::DestroyContext(context);
 std::cout<<"IMGUI_UI_CHECKS="<<checks<<" PASS; COPY_PASTE_CLEAR_CTRL_SHORTCUTS_AND_INPUT; REAL_CLIPBOARD_NOT_ACCESSED\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
