#pragma once
#include "FCCatalogData.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
namespace FCBoardCatalogLoader {
inline FCCatalogData::Table LoadBoardCatalog(const TCHAR* Filename,bool bHQ)
{
    const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("CatalogPreview"),Filename);
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
    if(!Reader)return {};
    const int64 N=Reader->TotalSize();
    if(N<=0 || N>static_cast<int64>(FCCatalogData::MaxFileSize))return {};
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(static_cast<int32>(N));
    Reader->Serialize(Bytes.GetData(),N);
    if(Reader->IsError())return {};
    return FCCatalogData::Parse(
        std::string_view(reinterpret_cast<const char*>(Bytes.GetData()),static_cast<std::size_t>(N)),bHQ);
}
}
