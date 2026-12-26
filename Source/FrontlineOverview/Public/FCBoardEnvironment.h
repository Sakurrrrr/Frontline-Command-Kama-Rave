#pragma once
#include <string_view>

// Environment data only. No turn rules, speed multipliers, session or player state.
namespace FCBoardEnvironment {
enum class Id {Shilna, Atnya};
struct Descriptor {
    Id Board;
    double X,Y; // Half extents of the playable board, in UE centimetres.
    std::string_view Label,Package;
    double MiniatureScale; // Relative scale of art and collision, not time.
    const char* SourceArtTag;
    const char* TerrainMesh;
};
inline constexpr Descriptor Shilna{Id::Shilna,11800.,8850.,"Shilna","/Game/Frontline/Maps/FullPort/ShilnaMatchPlus",1.,"Frontline.Shilna.Plus.SourceArt","SM_SP_3066"};
inline constexpr Descriptor Atnya{Id::Atnya,11800.,5900.,"Atnya","/Game/Frontline/Maps/FullPort/AtnyaMatch",8064./29484.,"Frontline.Atnya.SourceArt","SM_AT_02570"};
inline constexpr const Descriptor* Boards[]={&Shilna,&Atnya};

// Match a full package only (never a suffix). PIE adds UEDPIE_<instance>_ to
// the leaf, not to the directory. All callers get the same canonical descriptor.
inline constexpr const Descriptor* FindPackage(std::string_view Package,bool AllowPIE=true) {
    for(const auto* D: Boards) if(Package==D->Package) return D;
    const auto P=Package.rfind('/');
    if(!AllowPIE || P==std::string_view::npos)return nullptr;
    auto Leaf=Package.substr(P+1);
    if(Leaf.substr(0,7)!="UEDPIE_")return nullptr;
    Leaf.remove_prefix(7);
    const auto Sep=Leaf.find('_');
    if(Sep==0 || Sep==std::string_view::npos)return nullptr;
    for(char C:Leaf.substr(0,Sep))if(C<'0'||C>'9')return nullptr;
    Leaf.remove_prefix(Sep+1);
    for(const auto* D:Boards){
        const auto I=D->Package.rfind('/');
        if(D->Package.substr(0,I+1)==Package.substr(0,P+1) && D->Package.substr(I+1)==Leaf)return D;
    }
    return nullptr;
}
}
