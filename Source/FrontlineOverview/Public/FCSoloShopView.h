#pragma once
#include <FCSoloTreasury.h>
#include <array>
#include <optional>

namespace FCSoloShop {
inline constexpr int Tabs=8;
inline constexpr int Columns=3;
inline int Category(int Id) {
    return FCMenu::Known(Id)?(Id%24)/3:-1;
}
enum class Block { None,Unavailable,SoldOut,Insufficient,NotNow };
struct Tile {
    int Card=-1;
    int Price=0;
    int Stock=0;
    bool BuyEnabled=false;
    int InitialStock=0,Shortfall=0;
    Block Reason=Block::Unavailable;
};
using Tiles=std::vector<Tile>;
struct View {
    std::array<Tiles,Tabs> Categories;
    std::optional<Tile> Headquarters;
};

inline int StartingCategory(const View& Shop,int Preferred=-1){
    if(FCMenu::Index(Preferred,Tabs)&&!Shop.Categories[Preferred].empty())return Preferred;
    int Visible=-1;
    for(int I=0;I<Tabs;++I){
        const auto& Group=Shop.Categories[I];
        if(Group.empty())continue;
        if(Visible<0)Visible=I;
        if(std::any_of(Group.begin(),Group.end(),[](const Tile& T){return T.Stock>0;}))return I;
    }
    return Visible>=0?Visible:0;
}

inline Tile Observe(const FCSoloTreasury::State& Treasury,FCSoloTreasury::Side Side,int Id) {
    const auto Cell=Treasury.Get(Side,Id);
    const bool CanBuy=Treasury.CanBuy(Side,Id);
    const int Shortfall=std::max(0,Cell.Price-Treasury.BalanceMilli(Side)/FCSoloTreasury::Scale);
    const auto Reason=CanBuy?Block::None:Cell.Price<=0?Block::Unavailable:
        Cell.Stock<=0?Block::SoldOut:Shortfall>0?Block::Insufficient:Block::NotNow;
    return {Id,Cell.Price,Cell.Stock,CanBuy,Cell.InitialStock,Shortfall,Reason};
}

// Preserve the selected deck order (including the opening six), just as the Rust shop does.
// Dropping an exhausted card would change selection order and cursor position, so keep its tile.
inline std::optional<View> Make(const FCSoloTreasury::State& Treasury,
                                FCSoloTreasury::Side Side,const FCMenu::Items& Deck) {
    if((Side!=FCSoloTreasury::Side::First&&Side!=FCSoloTreasury::Side::Second)||
       FCMenu::Validate(Deck)!=FCMenu::Reject::None)return {};
    View Out;
    for(const int Id:Deck) {
        const auto Entry=Observe(Treasury,Side,Id);
        if(Entry.Price<=0)return {};
        Out.Categories[Category(Id)].push_back(Entry);
    }
    const auto HQ=Observe(Treasury,Side,48);
    if(HQ.Price>0)Out.Headquarters=HQ;
    return Out;
}
}
