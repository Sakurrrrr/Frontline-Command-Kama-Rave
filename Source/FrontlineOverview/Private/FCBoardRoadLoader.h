#pragma once
#include "FCAuthoredMap.h"
#include "FCDriveNetwork.h"
#include "FCBoardRoadResources.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"

// Load only the exact current authored game board's local packed partial hints.
// The resource is immutable for the game process. Loose staged NonUFS data
// follows the same ProjectContentDir convention as the existing catalog.
namespace FCBoardRoadLoader {
inline bool Load(FCBoardEnvironment::Id Map){
    if(!FCDrive::Get(Map)){
        const TCHAR* GridName=Map==FCBoardEnvironment::Id::Shilna?TEXT("shilna.fcdrive"):
            Map==FCBoardEnvironment::Id::Atnya?TEXT("atnya.fcdrive"):nullptr;
        if(GridName){
            const auto GridPath=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("BoardNavigation"),GridName);
            TUniquePtr<FArchive> Stream(IFileManager::Get().CreateFileReader(*GridPath));
            if(Stream&&Stream->TotalSize()>0&&Stream->TotalSize()<=static_cast<int64>(FCDrive::MaxBytes)){
                TArray<uint8> Raw;Raw.SetNumUninitialized(static_cast<int32>(Stream->TotalSize()));
                Stream->Serialize(Raw.GetData(),Raw.Num());
                const bool Ready=!Stream->IsError()&&FCDrive::Install(
                    {reinterpret_cast<const char*>(Raw.GetData()),static_cast<std::size_t>(Raw.Num())},Map);
                UE_LOG(LogTemp,Log,TEXT("FRONTLINE_DRIVE_GRID file=%s ready=%d"),GridName,int(Ready));
            }else{
                UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_DRIVE_GRID file=%s ready=0 fallback"),GridName);
            }
        }
    }
    const auto Existing=FCBoardRoadResources::MaskFor(Map);
    if(Existing.Ready())return true;
    const TCHAR* Filename=Map==FCBoardEnvironment::Id::Shilna?TEXT("shilna.fcnr"):
        Map==FCBoardEnvironment::Id::Atnya?TEXT("atnya.fcnr"):nullptr;
    if(!Filename)return false;
    const auto Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("BoardNavigation"),Filename);
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
    if(!Reader)return false;
    const auto N=Reader->TotalSize();
    if(N<=0||N>static_cast<int64>(FCBoardRoadPacked::MaxFileBytes))return false;
    TArray<uint8> Bytes;Bytes.SetNumUninitialized(static_cast<int32>(N));
    Reader->Serialize(Bytes.GetData(),N);
    if(Reader->IsError())return false;
    const bool Ok=FCBoardRoadResources::InstallMask(
        {reinterpret_cast<const char*>(Bytes.GetData()),static_cast<std::size_t>(N)},Map,FCAuthoredMap::MapSetRevision);
    UE_LOG(LogTemp, Log,TEXT("FRONTLINE_ROAD_HINTS map=%s partial_available=%d"),
        Map==FCBoardEnvironment::Id::Shilna?TEXT("shilna"):TEXT("atnya"),int(Ok));
    return Ok;
}
}
