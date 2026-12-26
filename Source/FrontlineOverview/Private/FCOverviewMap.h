#pragma once
#include <algorithm>
#include <cmath>
namespace FCOverviewMap {
struct Point { double x=0,y=0; };
struct Rect { double x=0,y=0,w=0,h=0; };
constexpr double X=5900,Y=4650;
struct Extents { double X,Y; };
inline constexpr Extents Standard{X,Y},Compact{11800.,8850.};
inline Rect Layout(int width,int height,Extents Board=Standard) {
    if(width<900||height<400)return {};
    constexpr double w=168;
    const double h=w*Board.Y/Board.X;
    // Shared LAN-derived rail reserves the same space in every gameplay HUD.
    return {width-w-16,height-h-70,w,h};
}
inline Rect ReserveHud(double Width,bool Inspected) {
    const double Panel=std::min(695.,Width-24.);
    if(Panel<275.)return {};
    return {12.,(Inspected?77.:51.)+49.,Panel,23.};
}
inline Rect ReadyHud(double Width,bool Inspected) {
    const auto Reserve=ReserveHud(Width,Inspected);
    if(Reserve.w<460.)return {};
    return {Reserve.x+Reserve.w-136.,Reserve.y,136.,Reserve.h};
}
inline bool Contains(Rect r,double x,double y) {
    return r.w>0 && r.h>0 && x>=r.x && x<=r.x+r.w && y>=r.y && y<=r.y+r.h;
}
enum class CameraPick { None,Home,Overview };
inline Rect CameraButton(Rect Mini,bool Home){
    if(Mini.w<=0.||Mini.y<28.)return {};
    const double Half=Mini.w*.5;
    return {Home?Mini.x:Mini.x+Half+2.,Mini.y-26.,Half-2.,21.};
}
inline CameraPick PickCamera(Rect Mini,double CursorX,double CursorY){
    if(Contains(CameraButton(Mini,true),CursorX,CursorY))return CameraPick::Home;
    if(Contains(CameraButton(Mini,false),CursorX,CursorY))return CameraPick::Overview;
    return CameraPick::None;
}
inline bool ToWorld(Rect r,double x,double y,double& wx,double& wy,Extents Board=Standard) {
    if(!(r.w>0&&r.h>0&&x>=r.x&&x<=r.x+r.w&&y>=r.y&&y<=r.y+r.h))return false;
    wx=2*Board.X*(x-r.x)/r.w-Board.X; wy=2*Board.Y*(y-r.y)/r.h-Board.Y; return true;
}
inline bool UpdateDrag(Rect r,bool pressed,bool down,bool hasPointer,double x,double y,bool &active,double &wx,double &wy,Extents Board=Standard) {
    if(r.w<=0||r.h<=0){active=false;return false;}
    if(!down){active=false;return pressed&&hasPointer&&ToWorld(r,x,y,wx,wy,Board);}
    if(!hasPointer||!std::isfinite(x)||!std::isfinite(y))return false;
    if(pressed)active=Contains(r,x,y);
    if(!active)return false;
    return ToWorld(r,std::clamp(x,r.x,r.x+r.w),std::clamp(y,r.y,r.y+r.h),wx,wy,Board);
}
// Screen ray projected onto the fictional board. Horizon rays do not form ground points.
inline bool PlanePoint(double x,double y,double z,double dx,double dy,double dz,Point &p) {
    if(!std::isfinite(z)||!std::isfinite(dz)||z<0.||dz>=-1e-5)return false;
    const double t=-z/dz;
    p={x+t*dx,y+t*dy};
    return std::isfinite(p.x)&&std::isfinite(p.y);
}
inline bool ClipToBoard(Point &a,Point &b,Extents Board=Standard) {
    if(!std::isfinite(a.x)||!std::isfinite(a.y)||!std::isfinite(b.x)||!std::isfinite(b.y))return false;
    const double dx=b.x-a.x,dy=b.y-a.y;
    double lo=0.,hi=1.;
    auto cut=[&](double p,double q) {
        if(std::abs(p)<1e-10)return q>=0.;
        const double t=q/p;
        if(p<0.)lo=std::max(lo,t);else hi=std::min(hi,t);
        return lo<=hi;
    };
    if(!cut(-dx,a.x+Board.X)||!cut(dx,Board.X-a.x)||!cut(-dy,a.y+Board.Y)||!cut(dy,Board.Y-a.y))return false;
    b={a.x+hi*dx,a.y+hi*dy};
    a={a.x+lo*dx,a.y+lo*dy};
    return std::abs(a.x-b.x)>1e-6||std::abs(a.y-b.y)>1e-6;
}
inline Point ToPanel(Rect r,double wx,double wy,Extents Board=Standard) {
    return {r.x+r.w*std::clamp((wx+Board.X)/(2*Board.X),0.,1.),
            r.y+r.h*std::clamp((wy+Board.Y)/(2*Board.Y),0.,1.)};
}
}
