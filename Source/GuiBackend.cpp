#include "GuiBackend.h"
#include "Ui.h"
#include "WindowPlacement.h"
#include "XPLMGraphics.h"
#include "XPLMUtilities.h"
#include "backends/imgui_impl_opengl2.h"
#include <windows.h>
#include <algorithm>
void NativeBridgeSetViewportOrigin(int,int);
namespace nativebridge {
namespace {
std::string clipboardBuffer;
const char* getClipboard(ImGuiContext*){
 clipboardBuffer.clear();if(!OpenClipboard(nullptr))return "";auto data=GetClipboardData(CF_UNICODETEXT);
 if(data){auto bytes=GlobalSize(data);auto text=static_cast<const wchar_t*>(GlobalLock(data));if(text&&bytes>=2&&bytes<=1024*1024){size_t count=0,max=bytes/sizeof(wchar_t);while(count<max&&text[count])++count;if(count<max){int n=WideCharToMultiByte(CP_UTF8,0,text,int(count),nullptr,0,nullptr,nullptr);if(n>0){clipboardBuffer.resize(size_t(n));WideCharToMultiByte(CP_UTF8,0,text,int(count),clipboardBuffer.data(),n,nullptr,nullptr);}}}if(text)GlobalUnlock(data);}CloseClipboard();return clipboardBuffer.c_str();
}
void setClipboard(ImGuiContext*,const char* text){
 if(!text)return;int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,nullptr,0);if(count<=0||count>512*1024||!OpenClipboard(nullptr))return;
 auto memory=GlobalAlloc(GMEM_MOVEABLE,size_t(count)*sizeof(wchar_t));if(memory){auto target=static_cast<wchar_t*>(GlobalLock(memory));bool ready=target&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,target,count)>0;if(target)GlobalUnlock(memory);if(ready&&EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory))memory=nullptr;if(memory)GlobalFree(memory);}CloseClipboard();
}
ImGuiKey translate(unsigned char v){switch(v){case XPLM_VK_BACK:return ImGuiKey_Backspace;case XPLM_VK_TAB:return ImGuiKey_Tab;case XPLM_VK_RETURN:case XPLM_VK_ENTER:case XPLM_VK_NUMPAD_ENT:return ImGuiKey_Enter;case XPLM_VK_ESCAPE:return ImGuiKey_Escape;case XPLM_VK_SPACE:return ImGuiKey_Space;case XPLM_VK_PRIOR:return ImGuiKey_PageUp;case XPLM_VK_NEXT:return ImGuiKey_PageDown;case XPLM_VK_END:return ImGuiKey_End;case XPLM_VK_HOME:return ImGuiKey_Home;case XPLM_VK_LEFT:return ImGuiKey_LeftArrow;case XPLM_VK_RIGHT:return ImGuiKey_RightArrow;case XPLM_VK_UP:return ImGuiKey_UpArrow;case XPLM_VK_DOWN:return ImGuiKey_DownArrow;case XPLM_VK_INSERT:return ImGuiKey_Insert;case XPLM_VK_DELETE:return ImGuiKey_Delete;default:break;}
 if(v>=XPLM_VK_A&&v<=XPLM_VK_Z)return ImGuiKey(ImGuiKey_A+v-XPLM_VK_A);if(v>=XPLM_VK_0&&v<=XPLM_VK_9)return ImGuiKey(ImGuiKey_0+v-XPLM_VK_0);return ImGuiKey_None;
}
}
GuiWindow::GuiWindow(const Settings& bounds,std::function<void()> render,std::function<void(int,int,int,int)> geometry):render_(std::move(render)),geometry_(std::move(geometry)){
 context_=ImGui::CreateContext();if(!context_)throw std::runtime_error("IMGUI_CONTEXT_FAILED");ImGui::SetCurrentContext(context_);auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.BackendPlatformName="Native XPLM";ImFontConfig font;font.SizePixels=16;io.Fonts->AddFontDefault(&font);auto& platform=ImGui::GetPlatformIO();platform.Platform_GetClipboardTextFn=getClipboard;platform.Platform_SetClipboardTextFn=setClipboard;styleUi();
 if(!ImGui_ImplOpenGL2_Init()){ImGui::DestroyContext(context_);context_=nullptr;throw std::runtime_error("IMGUI_RENDERER_FAILED");}
 std::vector<ScreenRect> screens;XPLMGetAllMonitorBoundsGlobal([](int,int l,int t,int r,int b,void* ref){static_cast<std::vector<ScreenRect>*>(ref)->push_back({l,t,r,b});},&screens);
 if(screens.empty()){ScreenRect desktop;XPLMGetScreenBoundsGlobal(&desktop.left,&desktop.top,&desktop.right,&desktop.bottom);screens.push_back(desktop);}
 const auto placed=placeWindow({bounds.left,bounds.top,bounds.left+bounds.width,bounds.top-bounds.height},screens);
 XPLMCreateWindow_t p{};p.structSize=sizeof(p);p.left=placed.left;p.top=placed.top;p.right=placed.right;p.bottom=placed.bottom;p.visible=1;p.drawWindowFunc=draw;p.handleMouseClickFunc=mouse;p.handleRightClickFunc=rightMouse;p.handleKeyFunc=key;p.handleCursorFunc=cursor;p.handleMouseWheelFunc=wheel;p.refcon=this;p.decorateAsFloatingWindow=xplm_WindowDecorationRoundRectangle;p.layer=xplm_WindowLayerFloatingWindows;
 window_=XPLMCreateWindowEx(&p);if(!window_){ImGui_ImplOpenGL2_Shutdown();ImGui::DestroyContext(context_);context_=nullptr;throw std::runtime_error("WINDOW_CREATE_FAILED");}XPLMSetWindowTitle(window_,"Native Hoppie Bridge");XPLMSetWindowResizingLimits(window_,480,360,1200,1000);lastFrame_=std::chrono::steady_clock::now();
}
GuiWindow::~GuiWindow(){if(!context_)return;releaseFocus();XPLMDestroyWindow(window_);ImGui::SetCurrentContext(context_);ImGui_ImplOpenGL2_Shutdown();ImGui::DestroyContext(context_);}
void GuiWindow::show(){XPLMSetWindowIsVisible(window_,1);}
void GuiWindow::releaseFocus(){if(!context_)return;ImGui::SetCurrentContext(context_);ImGui::GetIO().ClearInputKeys();ImGui::GetIO().ClearInputMouse();ImGui::GetIO().AddFocusEvent(false);textActive_=false;if(XPLMHasKeyboardFocus(window_))XPLMTakeKeyboardFocus(nullptr);}
void GuiWindow::poll(){if(window_&&!XPLMGetWindowIsVisible(window_))releaseFocus();}
void GuiWindow::draw(XPLMWindowID window,void* ref){auto& s=*static_cast<GuiWindow*>(ref);if(s.window_!=window||!s.context_)return;try{
 ImGui::SetCurrentContext(s.context_);int left,top,right,bottom;XPLMGetWindowGeometry(window,&left,&top,&right,&bottom);auto now=std::chrono::steady_clock::now();auto& io=ImGui::GetIO();io.DisplaySize={float(std::max(1,right-left)),float(std::max(1,top-bottom))};io.DeltaTime=std::clamp(std::chrono::duration<float>(now-s.lastFrame_).count(),1.0f/240,0.5f);s.lastFrame_=now;
 XPLMSetGraphicsState(0,0,0,0,1,0,0);ImGui_ImplOpenGL2_NewFrame();ImGui::NewFrame();s.textActive_=false;s.render_();
 if(s.textActive_&&!XPLMHasKeyboardFocus(window))XPLMTakeKeyboardFocus(window);else if(!s.textActive_&&XPLMHasKeyboardFocus(window)){s.returningFocus_=true;XPLMTakeKeyboardFocus(nullptr);s.returningFocus_=false;io.ClearInputKeys();}
 ImGui::Render();NativeBridgeSetViewportOrigin(left,bottom);ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
 int width=right-left,height=top-bottom;if(left!=s.lastLeft_||top!=s.lastTop_||width!=s.lastWidth_||height!=s.lastHeight_){s.lastLeft_=left;s.lastTop_=top;s.lastWidth_=width;s.lastHeight_=height;s.geometryChanged_=now;s.geometryPending_=true;}
 else if(s.geometryPending_&&now-s.geometryChanged_>std::chrono::milliseconds(600)){s.geometryPending_=false;s.geometry_(left,top,width,height);}
 }catch(...){XPLMDebugString("[NativeHoppieBridge] UI draw failed; bridge processing remains independent.\n");}}
int GuiWindow::mouse(XPLMWindowID w,int x,int y,XPLMMouseStatus status,void* ref){auto& s=*static_cast<GuiWindow*>(ref);if(s.window_!=w||!s.context_)return 0;ImGui::SetCurrentContext(s.context_);int left,top,right,bottom;XPLMGetWindowGeometry(w,&left,&top,&right,&bottom);auto& io=ImGui::GetIO();io.AddMousePosEvent(float(x-left),float(top-y));if(status==xplm_MouseDown){XPLMTakeKeyboardFocus(w);io.AddFocusEvent(true);io.AddMouseButtonEvent(0,true);}else if(status==xplm_MouseUp)io.AddMouseButtonEvent(0,false);return 1;}
int GuiWindow::rightMouse(XPLMWindowID w,int x,int y,XPLMMouseStatus status,void* ref){auto& s=*static_cast<GuiWindow*>(ref);if(s.window_!=w||!s.context_)return 0;ImGui::SetCurrentContext(s.context_);int left,top,right,bottom;XPLMGetWindowGeometry(w,&left,&top,&right,&bottom);auto& io=ImGui::GetIO();io.AddMousePosEvent(float(x-left),float(top-y));if(status==xplm_MouseDown)io.AddMouseButtonEvent(1,true);else if(status==xplm_MouseUp)io.AddMouseButtonEvent(1,false);return 1;}
void GuiWindow::key(XPLMWindowID w,char character,XPLMKeyFlags flags,char virtualKey,void* ref,int losing){auto& s=*static_cast<GuiWindow*>(ref);if(s.window_!=w||!s.context_)return;ImGui::SetCurrentContext(s.context_);auto& io=ImGui::GetIO();if(losing){if(s.returningFocus_){io.ClearInputKeys();return;}io.ClearInputKeys();io.ClearInputMouse();io.AddFocusEvent(false);return;}
 io.AddFocusEvent(true);io.AddKeyEvent(ImGuiMod_Ctrl,(flags&xplm_ControlFlag)!=0);io.AddKeyEvent(ImGuiMod_Shift,(flags&xplm_ShiftFlag)!=0);auto translated=translate(static_cast<unsigned char>(virtualKey));bool down=(flags&xplm_DownFlag)!=0;if(translated!=ImGuiKey_None)io.AddKeyEvent(translated,down);auto c=static_cast<unsigned char>(character);if(down&&!(flags&xplm_ControlFlag)&&c>=32&&c!=127)io.AddInputCharacter(c);}
XPLMCursorStatus GuiWindow::cursor(XPLMWindowID w,int x,int y,void* ref){auto& s=*static_cast<GuiWindow*>(ref);if(s.window_==w&&s.context_){ImGui::SetCurrentContext(s.context_);int left,top,right,bottom;XPLMGetWindowGeometry(w,&left,&top,&right,&bottom);ImGui::GetIO().AddMousePosEvent(float(x-left),float(top-y));}return xplm_CursorArrow;}
int GuiWindow::wheel(XPLMWindowID,int,int,int axis,int clicks,void* ref){auto& s=*static_cast<GuiWindow*>(ref);if(!s.context_)return 0;ImGui::SetCurrentContext(s.context_);ImGui::GetIO().AddMouseWheelEvent(axis==0?0:float(clicks),axis==0?float(clicks):0);return 1;}
}
