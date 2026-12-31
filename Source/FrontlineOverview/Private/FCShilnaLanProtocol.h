#pragma once
#include "FCCatalogData.h"
#include "FCCombatCatalog.h"
#include "FCMatchContract.h"
#include "FCAuthoredMap.h"
#include "FCSoloTreasury.h"
#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

// Compatibility only: the digest is deterministic, not authentication or a substitute
// for the host's authoritative catalog, validation, ownership and visibility rules.
namespace FCLanProtocol {
inline constexpr int Version=8; // Snapshot includes a short-lived, visibility-filtered animation cue.
inline constexpr std::string_view VersionText="8";
inline constexpr std::size_t MaxDeckCards=40,MaxUnitOrderIds=40,MaxDeckText=140;
static_assert(FCExpanded::Capacity-1<=std::numeric_limits<std::uint8_t>::max());
static_assert(FCSoloTreasury::MaxStock<=std::numeric_limits<std::uint8_t>::max());
static_assert(FCCatalogData::TotalIds==FCCombatCatalog::CardCount);
static_assert(FCSoloTreasury::MaxCash<=std::numeric_limits<std::uint16_t>::max());

constexpr bool Identity(int Group,int Local,int Stable){
    return Stable>=0&&FCCombatCatalog::StableCardId(Group,Local)==Stable&&FCCombatCatalog::Find(Stable)!=nullptr;
}
struct Digest {
    std::uint64_t Value=14695981039346656037ull;
    void Byte(std::uint8_t B){Value=(Value^B)*1099511628211ull;}
    void Number(std::uint64_t N){for(int I=0;I<8;++I)Byte(static_cast<std::uint8_t>(N>>(I*8)));}
    void Text(std::string_view S){Number(S.size());for(unsigned char C:S)Byte(C);}
};
inline std::string Hex(std::uint64_t D){
    constexpr char Digits[]="0123456789abcdef";
    std::string S(16,'0');
    for(int I=15;I>=0;--I){S[I]=Digits[D&15];D>>=4;}
    return S;
}
inline std::optional<std::string> Fingerprint(const FCCatalogData::Table& Cards,const FCCatalogData::Table& HQ){
    if(!Cards||!HQ||Cards.Rows.size()!=static_cast<std::size_t>(FCCatalogData::TotalIds-1)||HQ.Rows.size()!=1)return {};
    std::array<const FCCatalogData::Entry*,FCCatalogData::TotalIds> ById{};
    const auto Store=[&](const FCCatalogData::Entry& Row,bool Shared){
        if(!FCCombatCatalog::Find(Row.Id)||(Row.Id==FCCatalogData::HQId)!=Shared||ById[Row.Id]||
            Row.Local!=FCCatalogData::ExpectedLocal(Row.Id)||Row.Price<1||Row.Price>FCSoloTreasury::MaxCash||
            Row.Stock<1||Row.Stock>FCSoloTreasury::MaxStock)return false;
        ById[Row.Id]=&Row;return true;
    };
    for(const auto& Row:Cards.Rows)if(!Store(Row,false))return {};
    if(!Store(HQ.Rows.front(),true))return {};
    Digest H;H.Text("Frontline-LAN-Catalog");H.Number(Version);H.Number(ById.size());H.Number(FCExpanded::Capacity);
    H.Text(FCAuthoredMap::MapSetRevision);
    for(auto M:FCMatch::SelectableWorlds){H.Number(FCMatch::Index(M));const auto& W=FCMatch::Worlds[FCMatch::Index(M)];H.Text(W.Id);H.Text(W.Package);}
    // Canonical stable-ID order; harmless row reordering or line endings do not affect admission.
    // Hash the compiled fictional game-card metadata, data-table values and model alias identity,
    // without struct-padding/locale-dependent bytes.
    for(std::size_t I=0;I<ById.size();++I){
        const auto* R=ById[I];const auto* C=FCCombatCatalog::Find(static_cast<int>(I));
        if(!R||!C||C->LocalId!=R->Local||C->SlotCount>FCCombatCatalog::MaxSlots)return {};
        H.Number(I);H.Number(R->Local);H.Number(R->Price);H.Number(R->Stock);H.Text(R->Label);H.Text(R->Role);
        H.Number(C->Role);H.Number(C->bAir);H.Number(FCExpanded::Art(R->Local));H.Number(C->SlotCount);
        H.Number(std::bit_cast<std::uint64_t>(C->MaxHP));H.Number(std::bit_cast<std::uint64_t>(C->ArmorPct));
        for(std::size_t K=0;K<C->SlotCount;++K){
            const auto& A=C->Slots[K];H.Number(std::bit_cast<std::uint32_t>(A.Power));
            H.Number(std::bit_cast<std::uint32_t>(A.BoardRange));H.Number(std::bit_cast<std::uint32_t>(A.DelaySeconds));
            H.Number(static_cast<std::uint8_t>(A.Action));
        }
    }
    return Hex(H.Value);
}
inline bool Compatible(std::string_view VersionField,std::string_view CatalogField,std::string_view Expected){
    if(VersionField!=VersionText||Expected.size()!=16||CatalogField!=Expected)return false;
    for(char C:Expected)if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')))return false;
    return true;
}
inline bool ParseDeck(int Group,int Slot,std::string_view Raw,FCMatch::DeckSnapshot& Out){
    if(!FCMenu::Index(Group,FCMenu::Groups)||!FCMenu::Index(Slot,FCMenu::Slots)||Raw.empty()||Raw.size()>MaxDeckText)return false;
    FCMatch::DeckSnapshot D;D.Group=Group;D.Slot=Slot;
    for(;;){
        const auto Dash=Raw.find('-');const auto Field=Raw.substr(0,Dash);int Local=-1;
        if(!FCCatalogData::Integer(Field,FCExpanded::Capacity-1,Local)||!FCMenu::Known(Local)||
            D.Items.size()>=MaxDeckCards||!Identity(Group,Local,FCCombatCatalog::StableCardId(Group,Local)))return false;
        D.Items.push_back(Local);
        if(Dash==std::string_view::npos)break;
        Raw.remove_prefix(Dash+1);
    }
    if(FCMenu::Validate(D.Items)!=FCMenu::Reject::None)return false;
    Out=std::move(D);return true;
}
}
