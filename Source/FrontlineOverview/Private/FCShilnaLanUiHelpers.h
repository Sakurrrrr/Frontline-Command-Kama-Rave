#pragma once
#include "FCShilnaLanHudLayout.h"
#include "FCSoloShopView.h"
#include "FCFieldOrders.h"
#include "FCShilnaAtlasUnreal.h"
#include "FCShilnaHomeZone.h"
#include "FCInfantryTransportCatalog.h"
#include "FCCatalogData.h"
#include "FCRustRosterLabels.h"
#include "FCShilnaLanVisualAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
namespace FCLanUI {
using namespace FCShilnaLanHudLayout;
inline const FString& CardName(int Id){
    static const TArray<FString> Cache=[]{
        TArray<FString> N;N.SetNum(FCCombatCatalog::CardCount);
        for(bool HQ:{false,true}){
            TArray<uint8> Bytes;
            const auto P=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CatalogPreview"),HQ?TEXT("ue-hq.csv"):TEXT("ue-cards.csv"));
            if(!FFileHelper::LoadFileToArray(Bytes,*P)||!Bytes.Num())continue;
            const auto Data=FCCatalogData::Parse({reinterpret_cast<const char*>(Bytes.GetData()),static_cast<size_t>(Bytes.Num())},HQ);
            if(Data)for(const auto& R:Data.Rows)if(N.IsValidIndex(R.Id))N[R.Id]=UTF8_TO_TCHAR(R.Label.c_str());
        }
        for(int I=0;I<N.Num();++I)if(N[I].IsEmpty())N[I]=FString::Printf(TEXT("Карточка %d"),I);
        return N;
    }();
    static const FString Unknown=TEXT("Неизвестная карточка");
    return Cache.IsValidIndex(Id)?Cache[Id]:Unknown;
}
inline FString Short(FString Name,int Limit){if(Name.Len()>Limit)Name=Name.Left(FMath::Max(1,Limit-1))+TEXT("…");return Name;}
inline int GroupOf(const FFCLanPiece& P,int Fallback){return FCLanAsset::GroupOf(P.CardId,Fallback);}
inline UStaticMesh* Mesh(const FFCLanPiece& P,int Fallback){return FCLanAsset::Mesh(GroupOf(P,Fallback),P.Kind);}
inline TArray<int> Cards(const FFCLanView& V,int Category=-1){
    TArray<int> Out;
    if(Category==8){for(uint8 K:V.DeckCards)if(FCFieldOrders::Plane(K)&&V.FlightStock.IsValidIndex(K)&&V.FlightStock[K])Out.AddUnique(int(K));return Out;}
    for(uint8 K:V.DeckCards)if(FCMenu::Known(K)&&FCCombatCatalog::StableCardId(V.Group,K)>=0&&V.Price.IsValidIndex(K)&&V.Price[K]>0&&(Category<0||FCSoloShop::Category(K)==Category))Out.AddUnique(int(K));
    if(Category<0&&V.Price.IsValidIndex(48)&&V.Price[48]>0)Out.AddUnique(48);
    return Out;
}
inline const FCCombatCatalog::FCard* PieceCard(const FFCLanPiece& P){
    // Kind is the sparse local id, not a byte-sized global catalog index or a shelf position.
    return P.Id>0&&P.Seat<8&&P.CardId>=0&&FCCombatCatalog::StableCardId(P.Group,P.Kind)==P.CardId?FCCombatCatalog::Find(P.CardId):nullptr;
}
inline const FFCLanPiece* FirstSelected(const AFCLanController& PC){
    for(int Id:PC.Selected)if(const FFCLanPiece* P=PC.BoardView.Pieces.FindByPredicate([&PC,Id](const FFCLanPiece& P){return P.Id==Id&&P.Seat==PC.BoardView.Seat&&PieceCard(P);}))return P;
    return nullptr;
}
inline bool HasInfantry(const AFCLanController& PC){
    return PC.BoardView.Pieces.ContainsByPredicate([&](const FFCLanPiece& P){return PC.Selected.Contains(P.Id)&&P.Seat==PC.BoardView.Seat&&PieceCard(P)&&FCInfantryTransportCatalog::IsRiderLocal(P.Kind);});
}
inline bool OpenEntry(const FFCLanView& V,int Area){
    const auto M=static_cast<FCMatch::World>(V.MapId);if(!FCMatch::Playable(M))return false;
    const FCAuthoredMap::Scoped MapScope(M);
    return Area>=0&&Area<FCShilnaObjectiveAreas::MapCount()&&FCShilnaObjectiveAreas::MapAreas()[Area].IsEntrance&&(V.OpenEntranceMask&(1<<Area))!=0;
}
inline TArray<int> Entries(const FFCLanView& V){TArray<int> A;const auto M=static_cast<FCMatch::World>(V.MapId);if(!FCMatch::Playable(M))return A;const FCAuthoredMap::Scoped MapScope(M);for(int I=0;I<FCShilnaObjectiveAreas::MapCount();++I)if(OpenEntry(V,I))A.Add(I);return A;}
inline TArray<int> Carriers(const FFCLanView& V,int Rider){
    TArray<int> A;const int Default=FCInfantryTransportCatalog::DefaultCarrierLocal(Rider);
    if(Default>=0&&FCCombatCatalog::StableCardId(V.Group,Default)>=0)A.Add(Default);
    if(A.IsEmpty())return A;
    for(int I=0;I<V.CarrierStock.Num();++I)if(I!=Default&&V.CarrierStock.IsValidIndex(I)&&V.CarrierStock[I]>0&&FCInfantryTransportCatalog::IsPairedCarrierLocal(I)&&FCInfantryTransportCatalog::IsPermittedPair(V.Group,Rider,I))A.Add(I);
    return A;
}
inline int Cycle(const TArray<int>& A,int Current){if(!A.Num())return INDEX_NONE;const int Index=A.IndexOfByKey(Current);return A[(Index+1)%A.Num()];}
inline bool PointUnderCursor(AFCLanController& PC,FVector& O,FVector& D,FVector& At){
    if(!PC.DeprojectScreenPositionToWorld(PC.Mouse.X,PC.Mouse.Y,O,D)||D.Z>=-.001)return false;
    At=O-D*(O.Z/D.Z);FHitResult Hit;
    if(PC.GetWorld()->LineTraceSingleByChannel(Hit,O,O+D*80000.,ECC_Visibility))At=Hit.ImpactPoint;
    return true;
}
inline int UnderHouse(FVector Origin,FVector Ray,FVector Goal){
    const int H=FCShilnaHome::Pick(Origin,Ray);
    return H>=0?H:FCShilnaHomeZone::Lookup(FVector2D(Goal.X,Goal.Y));
}
inline int Price(const FFCLanView& V,int K){return FCCombatCatalog::StableCardId(V.Group,K)>=0&&V.Price.IsValidIndex(K)?V.Price[K]:0;}
inline int Stock(const FFCLanView& V,int K){return FCCombatCatalog::StableCardId(V.Group,K)>=0&&V.Stock.IsValidIndex(K)?V.Stock[K]:0;}
inline void Notice(AFCLanController& P,const TCHAR* S){P.LanNotice=S;P.LanNoticeUntil=P.GetWorld()->GetTimeSeconds()+2.3;}
}