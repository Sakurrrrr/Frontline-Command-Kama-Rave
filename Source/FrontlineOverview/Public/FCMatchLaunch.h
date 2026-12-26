#pragma once
#include "FCMatchContract.h"

// User-facing HQ launch contract. Historical map IDs remain valid for old fixtures,
// but cannot be launched by a player. Transport-specific options are added separately.
namespace FCMatchLaunch {
struct Plan { FCMatch::WorldSpec Environment; std::string Options; };
inline std::optional<Plan> Prepare(const FCMatch::Config& C,const FCMatch::DeckSnapshot& Deck) {
    if(!FCMatch::Valid(C)||!FCMatch::Playable(C.Map)||!FCMatch::Matches(C,Deck))return {};
    return Plan{FCMatch::Worlds[FCMatch::Index(C.Map)],FCMatch::Encode(C)};
}

// Keep the canonical match fields (including duplicates for strict parser rejection);
// listen/server/player metadata live in the enclosing travel URL, never in the rules.
inline std::optional<FCMatch::Config> ReadHostOptions(std::string_view Full,std::string_view Package) {
    std::string Kept;
    while(!Full.empty()){
        const auto Sep=Full.find('?');
        const auto Part=Full.substr(0,Sep);
        const auto Eq=Part.find('=');
        if(FCMatch::Find(FCMatch::Keys,Part.substr(0,Eq))>=0){
            if(Part.size()>256||Kept.size()+Part.size()+(!Kept.empty())>256)return {};
            if(!Kept.empty())Kept+='?';
            Kept.append(Part.data(),Part.size());
        }
        if(Sep==std::string_view::npos)break;
        Full.remove_prefix(Sep+1);
    }
    const auto C=FCMatch::Parse(Kept,Package);
    return C&&FCMatch::Playable(C->Map)?C:std::nullopt;
}
}
