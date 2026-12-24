#pragma once
// Shared pure UI identity/art facts. Gameplay and persistence remain canonical in
// FCCombatCatalog / FCExpanded. The legacy atlas is intentionally not regenerated.
#include "FCCombatCatalog.h"
#include "FCExpandedCards.h"
#include "FCRustUnitVisualAliases.h"
#include <cstddef>
namespace FCWorkshopFacts {
inline constexpr int PageSize=12,GroupCount=7,RoleCount=9,HQRole=8;
inline constexpr int AtlasColumns=20,AtlasRows=19,TileWidth=112,TileHeight=64;
inline constexpr int AtlasWidth=AtlasColumns*TileWidth,AtlasHeight=AtlasRows*TileHeight;
// The first 336 cells are RustVisual slots. These old builtin cells must not be reindexed.
inline constexpr int BuiltinThumbs[]={12,13,15,16,36,39,40,41,337,348,351,361,372,375,385,396,399,409,420,423,433,444,447,457,468,471,481,492,495};
inline constexpr int TileCount=336+static_cast<int>(sizeof(BuiltinThumbs)/sizeof(BuiltinThumbs[0]));
static_assert(TileCount<=AtlasColumns*AtlasRows);
inline constexpr bool ValidGroup(int g){return g>=0&&g<GroupCount;}
inline constexpr bool ValidRole(int r){return r>=0&&r<RoleCount;}
inline constexpr int CountryOf(int Id,int HQGroup){
    if(Id==FCCombatCatalog::HQCardId)return ValidGroup(HQGroup)?HQGroup:-1;
    return FCExpanded::ExpectedGroup(Id);
}
inline constexpr int ClassOf(int Id){
    if(Id==FCCombatCatalog::HQCardId)return HQRole;
    const auto* c=FCCombatCatalog::Find(Id);
    return c&&c->Role>=0&&c->Role<HQRole?c->Role:-1;
}
inline constexpr bool MetadataValid(int Id,int Local){
    const auto* c=FCCombatCatalog::Find(Id);
    const int g=CountryOf(Id,0);
    return c&&c->LocalId==Local&&ValidGroup(g)&&ValidRole(ClassOf(Id))&&
        FCCombatCatalog::StableCardId(g,Local)==Id;
}
inline constexpr int DeckCatalogId(int G,int Local){
    return Local==FCCombatCatalog::HQSlot?-1:FCCombatCatalog::StableCardId(G,Local);
}
inline constexpr bool VisibleForGroup(int Id,int Browse){
    return Id>=0&&Id<FCCombatCatalog::CardCount&&
        (Browse<0||Id==FCCombatCatalog::HQCardId||CountryOf(Id,Browse)==Browse);
}
inline constexpr int ArtSourceId(int Id){
    if(!FCExpanded::Added(Id))return Id;
    return FCCombatCatalog::StableCardId(FCExpanded::Group(Id),FCExpanded::Art(FCExpanded::Local(Id)));
}
inline constexpr int ThumbnailTile(int Group,int Local){
    const int Source=FCRustUnitVisual::KnownSource(Group,Local);
    if(Source<0)return -1;
    if(FCRustUnitVisual::UsesBuiltin(Group,Local)){
        for(int i=0;i<static_cast<int>(sizeof(BuiltinThumbs)/sizeof(BuiltinThumbs[0]));++i)
            if(BuiltinThumbs[i]==Source)return 336+i;
        return -1;
    }
    return Source<336?Source:-1;
}
inline constexpr int PageCount(int n){return n>0?(n+PageSize-1)/PageSize:0;}
static_assert(CountryOf(335,0)==6&&CountryOf(336,2)==2&&CountryOf(357,0)==6);
static_assert(CountryOf(358,0)==0&&CountryOf(567,0)==6&&CountryOf(568,0)==-1);
static_assert(DeckCatalogId(0,72)==358&&DeckCatalogId(6,FCExpanded::Local(567))==567);
static_assert(PageCount(568)==48&&PageCount(82)==7);
}

