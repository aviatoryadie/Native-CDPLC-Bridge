#pragma once
#include "Settings.h"
#include "XPLMDisplay.h"
#include "imgui.h"
#include <functional>
namespace nativebridge {
class GuiWindow {
 XPLMWindowID window_=nullptr;ImGuiContext* context_=nullptr;std::function<void()> render_;std::function<void(int,int,int,int)> geometry_;
 bool textActive_=false,returningFocus_=false;Time lastFrame_{},geometryChanged_{};int lastLeft_=0,lastTop_=0,lastWidth_=0,lastHeight_=0;bool geometryPending_=false;
 static void draw(XPLMWindowID,void*);static int mouse(XPLMWindowID,int,int,XPLMMouseStatus,void*);static int rightMouse(XPLMWindowID,int,int,XPLMMouseStatus,void*);
 static void key(XPLMWindowID,char,XPLMKeyFlags,char,void*,int);static XPLMCursorStatus cursor(XPLMWindowID,int,int,void*);static int wheel(XPLMWindowID,int,int,int,int,void*);
 void releaseFocus();
public:
 GuiWindow(const Settings&,std::function<void()>,std::function<void(int,int,int,int)>);
 ~GuiWindow();void show();void poll();void textActive(bool value){textActive_=value;}XPLMWindowID nativeWindow()const{return window_;}
};
}
