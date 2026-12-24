#pragma once
#include "FCShilnaFigureScale.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "FCRustVisualResolver.h"
namespace FCLanAsset {
inline int GroupOf(int Stable,int Fallback){
    if(FCExpanded::Added(Stable))return FCExpanded::Group(Stable);
    if(Stable>=0&&Stable<336)return Stable/48;
    if(Stable>336&&Stable<358)return (Stable-337)/3;
    return Fallback;
}
inline UStaticMesh* Mesh(int Group,int Local){return FCRustVisualResolver::Load(Group,Local,true).Mesh;}
inline double Scale(int Group,int Local){return FCShilnaFigureScale::VisualForMap(Group,Local);}
}
