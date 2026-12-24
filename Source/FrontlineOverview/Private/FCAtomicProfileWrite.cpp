#include "FCAtomicProfileWrite.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/SaveGame.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
    bool ValidSlot(const FString& Value){
        if(Value.IsEmpty()||Value.Len()>64)return false;
        for(TCHAR C:Value)if(!((C>=TEXT('A')&&C<=TEXT('Z'))||(C>=TEXT('a')&&C<=TEXT('z'))||
            (C>=TEXT('0')&&C<=TEXT('9'))||C==TEXT('_')))return false;
        return true;
    }
#if PLATFORM_WINDOWS
    // Same-directory staging: never truncate the destination on a failed write or replacement.
    bool WriteLocalProfile(const FString& Directory,const FString& Slot,const TArray<uint8>& Bytes)
    {
        if(!ValidSlot(Slot)||Bytes.IsEmpty()||Bytes.Num()>2*1024*1024)return false;
        const FString Root=FPaths::ConvertRelativePathToFull(Directory);
        IFileManager& Files=IFileManager::Get();
        if(!Files.DirectoryExists(*Root)&&!Files.MakeDirectory(*Root,true))return false;
        const FString Final=FPaths::Combine(Root,Slot+TEXT(".sav"));
        const FString Temporary=FPaths::Combine(Root,Slot+TEXT(".")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".tmp"));
        const HANDLE F=::CreateFileW(*Temporary,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(F==INVALID_HANDLE_VALUE)return false;
        const DWORD Expected=static_cast<DWORD>(Bytes.Num());
        DWORD Written=0;
        const bool bWrote=::WriteFile(F,Bytes.GetData(),Expected,&Written,nullptr)!=0&&Written==Expected;
        const bool bFlushed=bWrote&&::FlushFileBuffers(F)!=0;
        const bool bClosed=::CloseHandle(F)!=0;
        if(bFlushed&&bClosed&&::MoveFileExW(*Temporary,*Final,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0)return true;
        // Only our uniquely created staging file is eligible for cleanup.
        Files.Delete(*Temporary,false,false,true);
        return false;
    }
#endif
}
bool FCAtomicProfileWrite::Save(USaveGame* Save,const FString& LocalSlot)
{
    if(!IsValid(Save)||!ValidSlot(LocalSlot))return false;
#if PLATFORM_WINDOWS
    FString ConfiguredBackend;
    if(GConfig)GConfig->GetString(TEXT("PlatformFeatures"),TEXT("SaveGameSystemModule"),ConfiguredBackend,GEngineIni);
    // Respect platform-specific save backends instead of redirecting their records.
    if(ConfiguredBackend.IsEmpty())
    {
        TArray<uint8> Bytes;
        return UGameplayStatics::SaveGameToMemory(Save,Bytes)&&
            WriteLocalProfile(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SaveGames")),LocalSlot,Bytes);
    }
#endif
    return UGameplayStatics::SaveGameToSlot(Save,LocalSlot,0);
}
#if PLATFORM_WINDOWS && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCAtomicProfileWriteAudit,"Frontline.Menu.AtomicLocalProfile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCAtomicProfileWriteAudit::RunTest(const FString&)
{
    const FString Root=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
        TEXT("AtomicProfileFixtures"),FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    const FString Slot=TEXT("Fixture");
    const FString Path=FPaths::Combine(Root,Slot+TEXT(".sav"));
    const TArray<uint8> Old={10,20,30,40},Replacement={100,101,102};
    TestFalse(TEXT("Invalid slot path cannot escape fixture directory"),WriteLocalProfile(Root,TEXT("../Fixture"),Old));
    if(!TestTrue(TEXT("Create an isolated profile"),WriteLocalProfile(Root,Slot,Old)))return false;
    const HANDLE Lock=::CreateFileW(*Path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(!TestTrue(TEXT("Fixture destination can be held by a reader"),Lock!=INVALID_HANDLE_VALUE))return false;
    TestFalse(TEXT("Replacement denied while target is held"),WriteLocalProfile(Root,Slot,Replacement));
    ::CloseHandle(Lock);
    TArray<uint8> Bytes;
    TestTrue(TEXT("Original complete bytes survive denied replacement"),FFileHelper::LoadFileToArray(Bytes,*Path)&&Bytes==Old);
    TestTrue(TEXT("Replacement succeeds after permission is available"),WriteLocalProfile(Root,Slot,Replacement));
    TestTrue(TEXT("Final record contains only complete new bytes"),FFileHelper::LoadFileToArray(Bytes,*Path)&&Bytes==Replacement);
    TArray<FString> Temps;
    IFileManager::Get().FindFiles(Temps,*FPaths::Combine(Root,TEXT("*.tmp")),true,false);
    TestEqual(TEXT("No temporary writes left in slot directory"),Temps.Num(),0);
    return !HasAnyErrors();
}
#endif
