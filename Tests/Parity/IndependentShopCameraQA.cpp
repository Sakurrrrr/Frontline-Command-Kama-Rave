// Portable camera frame and pose; separate code review covers Slate wiring.
#include "FCReserveCameraInput.h"
#include "FCViewMath.h"
#include "FCShilnaLanHudLayout.h"
#include <cassert>
#include <cmath>
#include <iostream>

using K=FCReserveCamera::Key;using F=FCReserveCamera::Frame;
static bool eq(double a,double b){return std::abs(a-b)<1.e-7;}
static void step(FCView::Pose& p,F& f,double dt){
    p.Step(dt,f.Forward(),f.Side(),f.Yaw(),f.Pitch(),f.Zoom,f.DX,f.DY,FCView::RustPanMultiplier(f.Fast()));
    f.FinishFrame();
}
int main(){
    int n=0;
    for(int hz:{30,60,120,240})for(K key:{K::Forward,K::Back,K::Up,K::Down,K::Right,K::Left,K::ArrowRight,K::ArrowLeft}){
        F f;FCView::Pose p;p.yaw=0.;f.Set(key,true);
        const double x=p.x,y=p.y;
        for(int i=0;i<hz;++i) step(p,f,1./hz);
        assert(eq(std::hypot(p.x-x,p.y-y),.95*p.distance));auto end=p;
        f.Set(key,false);step(p,f,1./hz);assert(eq(p.x,end.x)&&eq(p.y,end.y));++n;
    }
    for(K key:{K::ShiftL,K::ShiftR}){
        F f;f.Set(key,true);f.Set(K::Forward,true);FCView::Pose p;
        step(p,f,.1);assert(std::hypot(p.x,p.y)>.95*p.distance*.1);
        f={};auto stop=p;step(p,f,.1);assert(eq(stop.x,p.x)&&eq(stop.y,p.y)&&!f.Fast());++n;
    }
    for(K key:{K::CtrlL,K::CtrlR}){
        F f;f.Set(K::Left,true);f.Set(key,true);assert(eq(f.Side(),0.));f.Set(K::ArrowLeft,true);
        assert(eq(f.Side(),-1.));f.Set(K::ArrowLeft,false);f.Set(key,false);assert(eq(f.Side(),-1.));++n;
    }
    for(K key:{K::ZoomIn,K::ZoomOut}){
        F f;f.Set(key,true);f.Set(key,true,true);assert(eq(f.Zoom,key==K::ZoomIn?1.:-1.));
        f.FinishFrame();assert(eq(f.Zoom,0.)&&f.Has(key));f.Set(key,false);assert(!f.Has(key));++n;
    }
    for(int w:{640,1280,1920})for(int h:{480,720,1080}){
        auto panel=FCShilnaLanHudLayout::Shop(w,h);auto buy=FCShilnaLanHudLayout::Buy(panel);
        assert(FCShilnaLanHudLayout::Hit(panel,buy.x+buy.w/2.,buy.y+buy.h/2.));
        assert(!FCShilnaLanHudLayout::Hit(panel,w-2.,h-2.)); ++n;
    }
    auto f=F{};f.Orbit=true;f.DX=30.;f.DY=10.;f.Wheel=1.;FCView::Pose p;
    step(p,f,.025);auto end=p;step(p,f,.025);assert(eq(p.yaw,end.yaw)&&eq(p.tilt,end.tilt)&&eq(f.Wheel,0.)&&f.Orbit);++n;
    std::cout<<"PASS "<<n<<" synthetic camera-frame / camera-math / shop-layout cases; excludes live input dispatch\n";
}