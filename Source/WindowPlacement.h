#pragma once
#include <algorithm>
#include <vector>
namespace nativebridge {
// X-Plane global desktop coordinates (boxels): y grows upward, so top > bottom.
struct ScreenRect {int left=0,top=0,right=0,bottom=0;bool operator==(const ScreenRect&)const=default;};
// Keeps a saved window position usable on this PC. If the window's title bar is
// visible on any screen it is left alone; otherwise (settings copied from a PC
// with other monitors, or a monitor unplugged) it is moved, and shrunk if needed,
// onto the screen it overlaps most, or the first screen.
inline ScreenRect placeWindow(ScreenRect w,const std::vector<ScreenRect>& screens){
 constexpr int TitleBar=30,MinVisibleWidth=100,MinVisibleHeight=20;
 auto valid=[](const ScreenRect& r){return r.right>r.left&&r.top>r.bottom;};
 std::vector<ScreenRect> usable;for(const auto& s:screens)if(valid(s))usable.push_back(s);
 if(usable.empty()||!valid(w))return w;
 for(const auto& s:usable){
  const int ox=std::min(w.right,s.right)-std::max(w.left,s.left),oy=std::min(w.top,s.top)-std::max(w.top-TitleBar,s.bottom);
  if(ox>=std::min(MinVisibleWidth,w.right-w.left)&&oy>=std::min(MinVisibleHeight,w.top-w.bottom))return w;
 }
 auto target=usable.front();long long best=0;
 for(const auto& s:usable){
  const long long ox=std::max(0,std::min(w.right,s.right)-std::max(w.left,s.left)),oy=std::max(0,std::min(w.top,s.top)-std::max(w.bottom,s.bottom));
  if(ox*oy>best){best=ox*oy;target=s;}
 }
 const int width=std::min(w.right-w.left,target.right-target.left),height=std::min(w.top-w.bottom,target.top-target.bottom);
 const int left=std::clamp(w.left,target.left,target.right-width),top=std::clamp(w.top,target.bottom+height,target.top);
 return {left,top,left+width,top-height};
}
}
