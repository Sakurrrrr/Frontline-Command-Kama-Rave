#include "FCAuthoredMap.h"
#include <cassert>
#include <string>
#include <iostream>

int main() {
 using namespace FCBoardEnvironment;
 unsigned tests=0;
 auto check=[&](bool ok){++tests;if(!ok){std::cerr<<"failed case "<<tests<<"\n";std::abort();}};
 for(auto map:FCMatch::SelectableWorlds) {
    auto id=FCAuthoredMap::ForWorld(map);
    auto& d=FCAuthoredMap::Desc(id);
    auto pkg=FCMatch::Worlds[FCMatch::Index(map)].Package;
    check(FindPackage(pkg)==&d);
    check(d.Package==pkg);
    check(FindPackage(pkg,false)==&d);
    auto slash=pkg.rfind('/');
    std::string dir(pkg.substr(0,slash+1)), leaf(pkg.substr(slash+1));
    for(auto number:{"0","1","12"}) {
      auto pie=dir+"UEDPIE_"+number+"_"+leaf;
      check(FindPackage(pie)==&d);
      check(FindPackage(pie,false)==nullptr);
    }
    for(auto invalid:{dir+"UEDPIE__"+leaf,dir+"UEDPIE_2x_"+leaf,dir+"Other"+leaf,dir+leaf+"Next",std::string("/Game/Other/")+leaf,leaf,dir+"UEDPIE_0_UEDPIE_1_"+leaf})check(!FindPackage(invalid));
    check(d.X==11800.);
    check(d.Y==(map==FCMatch::World::Shilna?8850.:5900.));
    check(d.MiniatureScale==(map==FCMatch::World::Shilna?1.:8064./29484.));
    auto bounds=FCAuthoredMap::Bounds(id);
    check(bounds.Max.X==d.X&&bounds.Max.Y==d.Y&&bounds.Min.X==-d.X&&bounds.Min.Y==-d.Y);
 }
 check(!FindPackage(FCMatch::HQ));
 for(const auto& w:FCMatch::Worlds)if(!FCMatch::PlayableWorldFromPackage(w.Package))check(!FindPackage(w.Package));
 check(!FindPackage(""));
 std::cout<<"PASS "<<tests<<" environment selection and geometry checks\n";
}
