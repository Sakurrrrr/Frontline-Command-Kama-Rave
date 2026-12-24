#pragma once
#include "FCCatalogData.h"
#include "FCMenuModel.h"
#include "scoring_parity.hpp"
#include <array>
#include <optional>

// A local card's price is usable without guessing a faction only when every
// published group agrees. Invalid, missing or conflicting rows reject the table.
namespace FCBoardCardPrices
{
    using Prices=std::array<int,FCExpanded::Capacity>;
    inline std::optional<Prices> Build(const FCCatalogData::Table& Rows)
    {
        if(!Rows || Rows.Rows.size()!=FCCatalogData::TotalIds-1)return std::nullopt;
        Prices Values{},Counts{};
        std::array<bool,FCCatalogData::TotalIds> Seen{};
        for(const auto& Row:Rows.Rows)
        {
            if(Row.Id<0 || Row.Id>=FCCatalogData::TotalIds || Seen[Row.Id] ||
               !FCMenu::Known(Row.Local) || FCCatalogData::ExpectedLocal(Row.Id)!=Row.Local ||
               Row.Price<=0 || Row.Price>fc::scoring_parity::MaxAward)return std::nullopt;
            Seen[Row.Id]=true;
            auto& V=Values[Row.Local];
            if(V && V!=Row.Price)return std::nullopt;
            V=Row.Price;
            ++Counts[Row.Local];
        }
        for(int I=0;I<FCExpanded::Capacity;++I)
            if(Counts[I]!=(FCMenu::Known(I)?FCMenu::Groups:0))return std::nullopt;
        return Values;
    }
}
