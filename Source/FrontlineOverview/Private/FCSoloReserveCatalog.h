#pragma once
#include "FCCatalogData.h"
#include "FCSoloTreasury.h"
#include <optional>

namespace FCSoloTreasury {
inline int CatalogId(int Group,int Local) {
    if(!FCMenu::Index(Group,FCMenu::Groups)||!FCMenu::Known(Local))return -1;
    return FCExpanded::Stable(Group,Local);
}
inline std::optional<std::vector<Card>> ShelfFromDeck(
        const FCCatalogData::Table& Table,int Group,const FCMenu::Items& Deck) {
    if(!Table||Table.Rows.size()!=static_cast<std::size_t>(FCCatalogData::TotalIds-1)||
       !FCMenu::Index(Group,FCMenu::Groups)||FCMenu::Validate(Deck)!=FCMenu::Reject::None)return {};
    std::array<const FCCatalogData::Entry*,FCCatalogData::TotalIds> ById{};
    for(const auto& Row:Table.Rows) {
        if(Row.Id<0||Row.Id>=FCCatalogData::TotalIds||Row.Id==FCCatalogData::HQId||ById[Row.Id]||
           Row.Price<1||Row.Price>MaxCash||Row.Stock<1||Row.Stock>MaxStock||
           FCCatalogData::ExpectedLocal(Row.Id)!=Row.Local)return {};
        ById[Row.Id]=&Row;
    }
    std::vector<Card> List;
    for(const auto Local:Deck) {
        const int Id=CatalogId(Group,Local);
        if(Id<0||Id>=FCCatalogData::TotalIds||!ById[Id])return {};
        const auto* Row=ById[Id];
        if(Row->Local!=Local)return {};
        List.push_back({Local,Row->Price,Row->Stock});
    }
    return List;
}

inline std::optional<std::vector<Card>> FullRosterFromCatalog(const FCCatalogData::Table& Table,
    const FCCatalogData::Table& HQ,int Group) {
    if(!HQ||HQ.Rows.size()!=1||HQ.Rows[0].Id!=FCCatalogData::HQId||HQ.Rows[0].Local!=48||
       !Table||Table.Rows.size()!=FCCatalogData::TotalIds-1||!FCMenu::Index(Group,FCMenu::Groups))return {};
    std::array<const FCCatalogData::Entry*,FCCatalogData::TotalIds> ById{};
    for(const auto& Row:Table.Rows) {
        if(Row.Id<0||Row.Id>=FCCatalogData::TotalIds||Row.Id==FCCatalogData::HQId||ById[Row.Id]||
           Row.Price<1||Row.Price>MaxCash||Row.Stock<1||Row.Stock>MaxStock||
           FCCatalogData::ExpectedLocal(Row.Id)!=Row.Local)return {};
        ById[Row.Id]=&Row;
    }
    const auto& H=HQ.Rows[0];
    if(H.Price<1||H.Price>MaxCash||H.Stock<1||H.Stock>MaxStock)return {};
    std::vector<Card> List;
    for(int Local=0;Local<FCExpanded::Capacity;++Local) {
        if(Local==48){List.push_back({48,H.Price,H.Stock});continue;}
        if(!FCMenu::Known(Local))continue;
        const int Id=CatalogId(Group,Local);
        if(Id<0||Id>=FCCatalogData::TotalIds||!ById[Id]||ById[Id]->Local!=Local)return {};
        const auto* Row=ById[Id];
        List.push_back({Local,Row->Price,Row->Stock});
    }
    return List.size()==FCExpanded::ArmyCards+1?std::optional<std::vector<Card>>(std::move(List)):std::nullopt;
}
}
