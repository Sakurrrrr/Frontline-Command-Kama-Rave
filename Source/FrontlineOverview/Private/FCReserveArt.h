#pragma once
#include "FCWorkshopFacts.h"
#include "FCFieldOrders.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
namespace FCReserveArt {
inline UTexture2D* Load(){
    static TWeakObjectPtr<UTexture2D> Previous;
    if(Previous.IsValid())return Previous.Get();
    TArray<uint8> Encoded;
    if(!FFileHelper::LoadFileToArray(Encoded,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CatalogPreview/FCWorkshopThumbnails.png"))))return nullptr;
    auto* Texture=FImageUtils::ImportBufferAsTexture2D(Encoded);
    if(!Texture||Texture->GetSizeX()!=FCWorkshopFacts::AtlasWidth||Texture->GetSizeY()!=FCWorkshopFacts::AtlasHeight)return nullptr;
    Previous=Texture;return Texture;
}
inline FBox2f Region(int32 Cell){
    constexpr int C=FCWorkshopFacts::AtlasColumns,R=FCWorkshopFacts::AtlasRows;
    return FBox2f(FVector2f((Cell%C+.01f)/C,(Cell/C+.01f)/R),FVector2f((Cell%C+.99f)/C,(Cell/C+.99f)/R));
}
}