// Standalone input integration test: no Unreal Editor, renderer, or game process.
#include "FCReserveCameraInput.h"
#include "FCViewMath.h"
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>
static int Checks=0;
static void check(bool Truth){++Checks;assert(Truth);}
int main(){
    using namespace FCReserveCamera;
    Frame f;check(!f.Fast()&&f.Forward()==0&&f.Side()==0);
    f.Set(Key::Forward,true);f.Set(Key::Up,true);check(f.Forward()==1);
    f.Set(Key::Forward,false);check(f.Forward()==1);f.Set(Key::Back,true);check(f.Forward()==0);
    f.Set(Key::Back,false);f.Set(Key::Up,false);check(f.Forward()==0);
    f.Set(Key::Left,true);check(f.Side()==-1);f.Set(Key::CtrlR,true);check(f.Side()==0);
    f.Set(Key::ArrowLeft,true);check(f.Side()==-1);f.Set(Key::Right,true);check(f.Side()==0);
    f={};f.Set(Key::PitchUp,true);f.Set(Key::PitchDownAlt,true);check(f.Pitch()==0);
    f.Set(Key::PitchUp,false);check(f.Pitch()==-1);f.Set(Key::YawRight,true);check(f.Yaw()==1);
    f.Set(Key::ShiftR,true);check(f.Fast());f.Set(Key::ZoomIn,true);f.Set(Key::ZoomIn,true,true);check(f.Zoom==1);
    f.Wheel=-2;f.DX=4;f.DY=5;f.FinishFrame();
    check(f.Wheel==0&&f.Zoom==0&&f.DX==0&&f.DY==0&&f.Fast()&&f.Yaw()==1);
    f={};check(!f.Fast()&&f.Held==0&&f.Zoom==0&&f.Wheel==0&&!f.Orbit);
    // Compare the same camera pose in regular-play and shop input for both turn
    // directions, fast/normal panning, three sample rates, held keys and release.
    for(const double dt:{1./30,1./60,1./144})for(int turn:{-1,1})for(bool fast:{false,true}){
        FCView::Pose board,shop;Frame state;state.Set(Key::Forward,true);state.Set(Key::Right,true);
        state.Set(turn>0?Key::YawRight:Key::YawLeft,true);state.Set(Key::ShiftL,fast);
        for(int i=0;i<60;++i){
            if(i==25)state.Set(Key::Forward,false);
            if(i==42)state.Set(Key::Right,false);
            board.Step(dt,i<25?1.:0.,i<42?1.:0.,turn,0.,0.,0.,0.,FCView::RustPanMultiplier(fast));
            shop.Step(dt,state.Forward(),state.Side(),state.Yaw(),state.Pitch(),state.Zoom,state.DX,state.DY,FCView::RustPanMultiplier(state.Fast()));
            check(std::abs(board.x-shop.x)<1e-8&&std::abs(board.y-shop.y)<1e-8&&std::abs(board.yaw-shop.yaw)<1e-8);
        }
    }
    std::printf("PASS: %d shop-camera input and pose checks\n",Checks);
}
