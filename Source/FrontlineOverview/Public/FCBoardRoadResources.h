#pragma once
#include "FCBoardEnvironment.h"
#include "FCBoardRoadGraph.h"
#include "FCBoardRoadMask.h"
#include "FCBoardRoadPacked.h"
#include <mutex>
#include <memory>
#include <array>

namespace FCBoardRoadResources {
// This generated resource is deliberately empty until a map's explicitly
// designated game-world road marker layer has passed designer review. Neither
// render geometry nor the minimap are road graphs.
#include "FCReviewedRoadGraphData.inl"
#include "FCReviewedRoadMaskData.inl"

inline constexpr FCBoardRoadGraph::View For(FCBoardEnvironment::Id Map){
    switch(Map){
        case FCBoardEnvironment::Id::Shilna:return ReviewedShilna;
        case FCBoardEnvironment::Id::Atnya:return ReviewedAtnya;
        default:return {};
    }
}
inline const FCBoardRoadMask::Prepared& StaticMaskFor(FCBoardEnvironment::Id Map){
    switch(Map){
        case FCBoardEnvironment::Id::Shilna:{
            static const FCBoardRoadMask::Prepared M(ReviewedShilnaMask);return M;
        }
        case FCBoardEnvironment::Id::Atnya:{
            static const FCBoardRoadMask::Prepared M(ReviewedAtnyaMask);return M;
        }
        default:{
            static const FCBoardRoadMask::Prepared Empty({});return Empty;
        }
    }
}
// Canonical game-local asset independent of session mode. The shared_ptr lease
// protects the backing sparse runs for the entire query.
inline std::array<std::shared_ptr<const FCBoardRoadPacked::Owned>,2> LoadedMasks{};
inline std::mutex LoadedMaskMutex;
struct MaskLease {
    std::shared_ptr<const FCBoardRoadPacked::Owned> Owner;
    const FCBoardRoadMask::Prepared* Mask=nullptr;
    bool Ready()const{return Mask&&Mask->Ready();}
    const FCBoardRoadMask::Prepared& Data()const{return *Mask;}
};
inline bool InstallMask(std::string_view Bytes,FCBoardEnvironment::Id Map,std::string_view Revision){
    const int I=FCBoardRoadPacked::BoardIndex(Map);if(I<0)return false;
    auto Candidate=FCBoardRoadPacked::Parse(Bytes,Map,Revision);
    const bool Ok=bool(Candidate);
    std::lock_guard<std::mutex> Guard(LoadedMaskMutex);LoadedMasks[I]=std::move(Candidate);return Ok;
}
inline MaskLease MaskFor(FCBoardEnvironment::Id Map){
    const int I=FCBoardRoadPacked::BoardIndex(Map);
    if(I>=0){std::shared_ptr<const FCBoardRoadPacked::Owned> P;{std::lock_guard<std::mutex> Guard(LoadedMaskMutex);P=LoadedMasks[I];}if(P)return {P,&P->Layer()};}
    return {{},&StaticMaskFor(Map)};
}

}
