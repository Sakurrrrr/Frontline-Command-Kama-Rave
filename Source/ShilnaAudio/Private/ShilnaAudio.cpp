#include "ShilnaAudio.h"
#include "CoreGlobals.h"
#include "Delegates/Delegate.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#endif
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Stats/Stats.h"
#include "UObject/Package.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, ShilnaAudio)
DEFINE_LOG_CATEGORY_STATIC(LogShilnaAudio,Log,All);

namespace
{
    constexpr int32 VoiceCount=22,LoopCount=8;
    constexpr int32 ShotGroup=7,ArmorGroup=19;
    constexpr TCHAR PlusPackage[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus");
    const TCHAR* AudioActivation()
    {
        const TCHAR* Args=FCommandLine::Get();
        if(FParse::Param(Args,TEXT("NoSound")) || FParse::Param(Args,TEXT("FCNoShilnaAudio")))return nullptr;
        if(FParse::Param(Args,TEXT("FCShilnaAudio")))return TEXT("explicit_opt_in");
#if PLATFORM_WINDOWS && UE_GAME && !UE_CLIENT && !WITH_EDITOR && !UE_SERVER
        return TEXT("packaged_default");
#else
        return nullptr;
#endif
    }
    constexpr TCHAR EffectsSection[]=TEXT("Frontline.Shilna.Audio");
    constexpr TCHAR EffectsKey[]=TEXT("EffectsPercent");
    FSimpleMulticastDelegate EffectsChanged;

    int32 PendingEffectsValue=INDEX_NONE;
    FString PendingEffectsIni;

    bool DecodeEffectsPercent(const FString& Text,int32& Out)
    {
        if(Text.Len()<1 || Text.Len()>3)return false;
        int32 Value=0;
        for(const TCHAR C:Text)
        {
            if(C<TEXT('0') || C>TEXT('9'))return false;
            Value=Value*10+(C-TEXT('0'));
        }
        if(Value>100)return false;
        Out=Value;
        return true;
    }

    bool TryDecodeEffectsArray(const TArray<FString>& Values,int32& Out)
    {
        return Values.Num()==1 && DecodeEffectsPercent(Values[0],Out);
    }

    bool TryReadStandaloneEffects(const FConfigFile& Config,int32& Out)
    {
        TArray<FString> Values;
        Config.GetArray(EffectsSection,EffectsKey,Values);
        return TryDecodeEffectsArray(Values,Out);
    }

    const FConfigBranch* FindEffectsBranch(const FString& Ini)
    {
        if(!GConfig || Ini.IsEmpty())return nullptr;
        const FConfigBranch* Branch=GConfig->FindBranchWithNoReload(FName(*Ini),Ini);
        return Branch && Branch->IniPath==Ini ? Branch : nullptr;
    }

    bool TryReadEffects(const FString& Ini,int32& Out)
    {
        const FConfigBranch* Selected=FindEffectsBranch(Ini);
        if(!Selected)return false;
        TArray<FString> Values;
        GConfig->GetArray(EffectsSection,EffectsKey,Values,Ini);
        return FindEffectsBranch(Ini)==Selected && TryDecodeEffectsArray(Values,Out);
    }

    bool TryReadPersistedEffects(const FString& Ini,int32& Out)
    {
        FString Contents;
        if(!FFileHelper::LoadFileToString(Contents,*Ini))return false;
        FConfigFile Stored;
        Stored.ProcessInputFileContents(FStringView(Contents),Ini);
        return TryReadStandaloneEffects(Stored,Out);
    }

    int32 ReadEffects(const FString& Filename)
    {
        if(Filename.IsEmpty())return 100;
        const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(Filename);
        int32 Cached=INDEX_NONE;
        if(!TryReadEffects(Ini,Cached))return 100;
        if(PendingEffectsIni==Ini && PendingEffectsValue==Cached)return Cached;

        // A merged config can collapse duplicate raw scalars. A cold read also checks disk.
        int32 Stored=INDEX_NONE;
        return TryReadPersistedEffects(Ini,Stored) && Stored==Cached ? Stored : 100;
    }

    bool StoreEffects(const FString& Filename,int32 Percent)
    {
        if(Filename.IsEmpty() || Percent<0 || Percent>100)return false;
        const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(Filename);
        const FConfigBranch* Selected=FindEffectsBranch(Ini);
        if(!Selected)return false;
        // The public cache operation guards the file and records one plain scalar assignment.
        if(!GConfig->SetInSection(EffectsSection,FName(EffectsKey),FString::FromInt(Percent),Ini))return false;
        int32 Written=INDEX_NONE;
        return FindEffectsBranch(Ini)==Selected && TryReadEffects(Ini,Written) && Written==Percent;
    }

    float ScaledGain(float Base,int32 Percent)
    {
        return Base*(float(Percent)/100.f);
    }

    bool PersistEffects(const FString& Filename,int32 Expected)
    {
        if(!GConfig || GConfig->AreFileOperationsDisabled() || Filename.IsEmpty() ||
           Expected<0 || Expected>100)return false;
        const TCHAR* Launch=FCommandLine::Get();
        if(FParse::Param(Launch,TEXT("nowrite")) ||
           (FParse::Param(Launch,TEXT("Multiprocess")) && !FParse::Param(Launch,TEXT("MultiprocessSaveConfig"))))
            return false;
        const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(Filename);
        const FConfigBranch* Branch=FindEffectsBranch(Ini);
        int32 Cached=INDEX_NONE;
        if(!Branch || Branch->InMemoryFile.NoSave ||
           !TryReadEffects(Ini,Cached) || Cached!=Expected || FindEffectsBranch(Ini)!=Branch)return false;

        // Already verified on disk: no need to flush a write that changes nothing.
        int32 Stored=INDEX_NONE;
        if(TryReadPersistedEffects(Ini,Stored) && Stored==Expected)return true;
        if(!GConfig->Flush(false,Ini))return false;

        // Flush can be a no-op; require one strictly decoded value in actual persisted bytes.
        Stored=INDEX_NONE;
        return TryReadPersistedEffects(Ini,Stored) && Stored==Expected;
    }
    constexpr float Blend=.28f;
    const FSoftObjectPath& BankPath()
    {
        static const FSoftObjectPath Path(TEXT("/Game/Frontline/ShilnaAudio/DA_SH_AudioBank.DA_SH_AudioBank"));
        return Path;
    }
    // Generated in Registration.json order. Reject a shifted or mislabelled bank.
    struct FRow { const TCHAR* Path; float Gain; bool Loop; };
    constexpr FRow Rows[]={
#include "ShilnaWaves.inl"
    };
    static_assert(UE_ARRAY_COUNT(Rows)==22);
}

int32 UShilnaAudioSubsystem::GetEffectsPercent()
{
    return ReadEffects(GGameUserSettingsIni);
}

void UShilnaAudioSubsystem::SetEffectsPercent(int32 Percent)
{
    if(!GConfig || GGameUserSettingsIni.IsEmpty())return;
    const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(GGameUserSettingsIni);
    const int32 Expected=FMath::Clamp(Percent,0,100);
    int32 Current=INDEX_NONE;
    int32 Stored=INDEX_NONE;
    if(TryReadEffects(Ini,Current) && Current==Expected)
    {
        // Do not write the same scalar twice during a drag/capture commit or when it is already saved.
        if(PendingEffectsIni==Ini && PendingEffectsValue==Expected)return;
        if(TryReadPersistedEffects(Ini,Stored) && Stored==Expected)return;
    }
    const int32 Previous=ReadEffects(Ini);
    // An explicit choice still repairs a missing/malformed 100% fallback.
    if(!StoreEffects(Ini,Expected))return;
    PendingEffectsIni=Ini;
    PendingEffectsValue=Expected;
    if(Previous!=Expected)EffectsChanged.Broadcast();
}

bool UShilnaAudioSubsystem::SaveEffectsPercent(int32 ExpectedPercent)
{
    if(GGameUserSettingsIni.IsEmpty())return false;
    const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(GGameUserSettingsIni);
    if(!PersistEffects(Ini,ExpectedPercent))return false;
    if(PendingEffectsIni==Ini && PendingEffectsValue==ExpectedPercent)
    {
        PendingEffectsIni.Reset();
        PendingEffectsValue=INDEX_NONE;
    }
    return true;
}

void UShilnaAudioSubsystem::RefreshEffects()
{
    EffectsPercent=GetEffectsPercent();
    if(EffectsPercent==0)
    {
        // Drop queued tails and motion history. Unmute only via the normal visibility path.
        if(bAudible){Silence();++Mutes;}
        bAudible=false;
    }
    else
    {
        for(int32 I=0;I<Voices.Num();++I)
            if(IsValid(Voices[I].Get()) && Voices[I]->IsPlaying())
                Voices[I]->SetVolumeMultiplier(ScaledGain(BaseGains[I],EffectsPercent));
    }
    if(bAudit)UE_LOG(LogShilnaAudio,Display,TEXT("SHILNA_AUDIO effects_percent=%d"),EffectsPercent);
}

bool UShilnaAudioSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const auto* World=Cast<UWorld>(Outer);
    // No Shilna audio subsystem in the HQ, other maps, or non-Game worlds.
    return World && World->GetOutermost()->GetName()==PlusPackage &&
        AudioActivation() && Super::ShouldCreateSubsystem(Outer);
}
bool UShilnaAudioSubsystem::DoesSupportWorldType(EWorldType::Type Type) const { return Type==EWorldType::Game; }
bool UShilnaAudioSubsystem::IsTickable() const { return IsInitialized() && (bAudible || bMatchRequested); }
TStatId UShilnaAudioSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UShilnaAudioSubsystem,STATGROUP_Tickables);
}
void UShilnaAudioSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UpdateAudible(); // Also runs when UE pauses the GameMode tick.
    if(bAudit && GetWorld()->GetRealTimeSeconds()>=NextAudit)
    {
        NextAudit=GetWorld()->GetRealTimeSeconds()+5.;
        Audit(TEXT("sample"));
    }
}
void UShilnaAudioSubsystem::Audit(const TCHAR* Phase)
{
    if(!bAudit) return;
    UE_LOG(LogShilnaAudio,Display,TEXT("SHILNA_AUDIO phase=%s ready=%d wave_count=%d cap=%d loop_cap=%d voice_peak=%d loop_peak=%d cue_none=%d cue_origin=%d cue_impact=%d cue_both=%d shot=%d armor=%d start=%d stop=%d drop=%d retire=%d mute=%d"),
        Phase,bAssetsReady,bAssetsReady?22:0,VoiceCount,LoopCount,Peak,PeakLoops,Cues[0],Cues[1],Cues[2],Cues[3],
        ShotsPlayed,ArmorPlayed,Starts,Stops,Drops,Retired,Mutes);
}
void UShilnaAudioSubsystem::RecordPeak()
{
    if(!bAudit) return;
    int32 All=0,Loops=0;
    for(int32 I=0;I<Voices.Num();++I)
        if(IsValid(Voices[I].Get()) && Voices[I]->IsPlaying()) {++All; Loops+=int32(I<LoopCount);}
    Peak=FMath::Max(Peak,All); PeakLoops=FMath::Max(PeakLoops,Loops);
}
void UShilnaAudioSubsystem::Fail(const TCHAR* What)
{
    UE_LOG(LogShilnaAudio,Warning,TEXT("SHILNA_AUDIO masked_disabled reason=%s"),What);
    bAssetsReady=false;
    bMatchRequested=false;
    bAudible=false;
    Silence();
    Bank=nullptr; WaveLoad.Reset(); BankLoad.Reset();
}
void UShilnaAudioSubsystem::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    if(W.GetNetMode()!=NM_Standalone || W.GetOutermost()->GetName()!=PlusPackage ||
       !W.AllowAudioPlayback() || !AudioActivation()) return;
    bAudit=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaAudioAudit"));
    Voices.SetNum(VoiceCount);
    BaseGains.SetNumZeroed(VoiceCount);
    EffectsChanged.AddUObject(this,&UShilnaAudioSubsystem::RefreshEffects);
    RefreshEffects();
    BankLoad=UAssetManager::GetStreamableManager().RequestAsyncLoad(BankPath());
    if(!BankLoad) Fail(TEXT("bank-request"));
}

void UShilnaAudioSubsystem::SetMatchAudible(bool bActive)
{
    if(!BankLoad) return;
    bMatchRequested=bActive;
    UpdateAudible(); // Before combat dispatch in the same gameplay tick.
}
void UShilnaAudioSubsystem::UpdateAudible()
{
    if(!BankLoad) return;
    if(!Bank && BankLoad->HasLoadCompleted())
    {
        Bank=Cast<UShilnaAudioBank>(BankPath().ResolveObject());
        if(!Bank || Bank->Waves.Num()!=UE_ARRAY_COUNT(Rows)){Fail(TEXT("bank-load-or-count"));return;}
        TArray<FSoftObjectPath> Paths;
        for(int32 I=0; I<UE_ARRAY_COUNT(Rows); ++I)
        {
            const FSoftObjectPath& P=Bank->Waves[I].ToSoftObjectPath();
            if(P!=FSoftObjectPath(Rows[I].Path)){Fail(TEXT("bank-order"));return;}
            Paths.Add(P);
        }
        WaveLoad=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
        if(!WaveLoad){Fail(TEXT("wave-request"));return;}
    }
    if(!bAssetsReady && WaveLoad && WaveLoad->HasLoadCompleted())
    {
        for(int32 I=0;I<UE_ARRAY_COUNT(Rows);++I)
        {
            const auto* W=Bank->Waves[I].Get();
            if(!IsValid(W) || bool(W->bLooping)!=Rows[I].Loop){Fail(TEXT("wave-load-or-loop"));return;}
        }
        bAssetsReady=true;
        // A single marker from the normal launcher. This proves loaded assets,
        // not an audible voice or waveform; detailed cue diagnostics stay opt-in.
        const TCHAR* Policy=AudioActivation();
        UE_LOG(LogShilnaAudio,Display,TEXT("SHILNA_AUDIO bank_ready policy=%s wave_count=22 effects_percent=%d"),
            Policy?Policy:TEXT("disabled"),EffectsPercent);
        Audit(TEXT("bank_verified"));
    }
    const auto* W=GetWorld();
    const auto* PC=W?W->GetFirstPlayerController():nullptr;
    const bool bReady=EffectsPercent>0 && bMatchRequested && bAssetsReady && W && !W->IsPaused() &&
        W->AllowAudioPlayback() && W->GetAudioDeviceRaw()!=nullptr && PC && PC->IsLocalController();
    if(!bReady && bAudible){Silence();++Mutes;Audit(TEXT("mute"));}
    if(bReady && !bAudible) Audit(TEXT("enter"));
    bAudible=bReady;
}

USoundWave* UShilnaAudioSubsystem::Wave(int32 Index) const
{
    if(!bAudible || !Bank || !Bank->Waves.IsValidIndex(Index)) return nullptr;
    auto* W=Bank->Waves[Index].Get();
    return IsValid(W) && bool(W->bLooping)==Rows[Index].Loop ? W : nullptr;
}

UAudioComponent* UShilnaAudioSubsystem::Voice(int32 Index)
{
    if(!bAudible || !Voices.IsValidIndex(Index)) return nullptr;
    if(IsValid(Voices[Index].Get())) return Voices[Index].Get();
    auto* C=NewObject<UAudioComponent>(GetTransientPackage(),NAME_None,RF_Transient);
    C->SetAutoActivate(false);
    C->bAutoDestroy=false;
    C->bCanPlayMultipleInstances=false;
    C->bAllowSpatialization=true;
    C->bIsUISound=false;
    FSoundAttenuationSettings A;
    A.bSpatialize=true; A.bAttenuate=true;
    A.AttenuationShapeExtents=FVector(1000.f,0.f,0.f);
    A.FalloffDistance=Index<8 ? 11500.f : 22000.f;
    C->SetOverrideAttenuation(true);
    C->SetAttenuationOverrides(A);
    C->RegisterComponentWithWorld(GetWorld());
    Voices[Index]=C;
    return C;
}

void UShilnaAudioSubsystem::Silence()
{
    for(auto& C:Voices) if(IsValid(C.Get())) C->Stop();
    for(auto& S:Slots) S=FSlot{};
    for(auto& R:Recent) R=FRecent{};
    MotionOwner[0]=MotionOwner[1]=INDEX_NONE;
    NextSample=0.;
}

void UShilnaAudioSubsystem::Deinitialize()
{
    EffectsChanged.RemoveAll(this);
    Audit(TEXT("teardown"));
    bMatchRequested=bAudible=false; Silence();
    for(auto& C:Voices) if(IsValid(C.Get())) C->DestroyComponent();
    Voices.Reset(); Bank=nullptr; WaveLoad.Reset(); BankLoad.Reset();
    Super::Deinitialize();
}

void UShilnaAudioSubsystem::OneShot(int32 First,int32 Count,int32 Group,const FVector& Site,FBag* Bag,int32 Owner)
{
    if(!bAudible || Site.ContainsNaN()) return;
    const double Now=GetWorld()->GetRealTimeSeconds();
    for(const auto& R:Recent)
        if(R.Group==Group && Now-R.Time<.09 && FVector::DistSquared(R.Site,Site)<240.*240.) {++Drops;return;}
    // 0..7 loops, 8..15 shots, 16..19 impacts, 20..21 changes of motion.
    const int32 Begin=Group==ShotGroup?8:Group==ArmorGroup?16:20;
    const int32 End=Begin==8?16:Begin==16?20:22;
    int32 Id=Begin;
    while(Id<End && IsValid(Voices[Id].Get()) && Voices[Id]->IsPlaying()) ++Id;
    if(Id==End) {++Drops;return;}
    int32 Pick=First;
    if(Bag)
    {
        if(Bag->Left.IsEmpty())
        {
            for(int32 I=0;I<Count;++I) if(Wave(First+I)) Bag->Left.Add(First+I);
            for(int32 J=Bag->Left.Num()-1;J>0;--J) Bag->Left.Swap(J,Random.RandRange(0,J));
            if(Bag->Left.Num()>1 && Bag->Left.Last()==Bag->Last) Bag->Left.Swap(0,Bag->Left.Num()-1);
        }
        if(Bag->Left.IsEmpty()) return;
        Pick=Bag->Left.Pop(EAllowShrinking::No); Bag->Last=Pick;
    }
    auto* Sound=Wave(Pick); if(!Sound) return;
    auto* C=Voice(Id); if(!C) return;
    C->SetWorldLocation(Site); C->SetSound(Sound);
    BaseGains[Id]=Rows[Pick].Gain;
    C->SetVolumeMultiplier(ScaledGain(BaseGains[Id],EffectsPercent)); C->Play();
    Recent[Id-8]={Site,Now,Group};
    if(Id>=20) MotionOwner[Id-20]=Owner;
    if(Group==ShotGroup) ++ShotsPlayed;
    else if(Group==ArmorGroup) ++ArmorPlayed;
    else if(Group==2) ++Starts;
    else ++Stops;
    RecordPeak();
}

void UShilnaAudioSubsystem::CombatCue(bool bOriginVisible,bool bImpactVisible,
    const TOptional<FVector>& VisibleOrigin,const TOptional<FVector>& VisibleArmor)
{
    if(!bAudible) return;
    ++Cues[int32(bOriginVisible)+2*int32(bImpactVisible)];
    if(bOriginVisible && VisibleOrigin.IsSet()) OneShot(7,3,ShotGroup,VisibleOrigin.GetValue(),&Shots);
    if(bImpactVisible && VisibleArmor.IsSet()) OneShot(19,3,ArmorGroup,VisibleArmor.GetValue(),&Hits);
}

bool UShilnaAudioSubsystem::NeedsMotorSample()
{
    if(!bAudible) return false;
    const double Now=GetWorld()->GetRealTimeSeconds();
    if(Now<NextSample) return false;
    NextSample=Now+.125;
    return true;
}

void UShilnaAudioSubsystem::Retire(int32 Slot)
{
    for(int32 J=2*Slot;J<2*Slot+2;++J)
        if(IsValid(Voices[J].Get()) && Voices[J]->IsPlaying()) Voices[J]->FadeOut(.065f,0.f);
    for(int32 J=0;J<2;++J)
        if(MotionOwner[J]==Slots[Slot].Id)
        {
            if(IsValid(Voices[20+J].Get()) && Voices[20+J]->IsPlaying()) Voices[20+J]->FadeOut(.065f,0.f);
            MotionOwner[J]=INDEX_NONE;
        }
    ++Retired;
    Slots[Slot]=FSlot{};
}

void UShilnaAudioSubsystem::Forget(int32 Id)
{
    if(bAudible) for(int32 I=0;I<4;++I) if(Slots[I].Id==Id) Retire(I);
}

void UShilnaAudioSubsystem::Loop(int32 Slot,const FVector& Site,bool bMoving)
{
    const int32 Base=Slot*2;
    const int32 Want=Base+int32(bMoving),Other=Base+int32(!bMoving);
    const int32 Row=(Slots[Slot].bTracked?0:4)+int32(bMoving);
    if(IsValid(Voices[Other].Get()) && Voices[Other]->IsPlaying()) Voices[Other]->FadeOut(Blend,0.f);
    auto* Sound=Wave(Row); if(!Sound) return;
    auto* C=Voice(Want); if(!C) return;
    C->Stop(); C->SetWorldLocation(Site); C->SetSound(Sound);
    BaseGains[Want]=Rows[Row].Gain;
    C->SetVolumeMultiplier(ScaledGain(BaseGains[Want],EffectsPercent));
    C->FadeIn(Blend,1.f,Random.FRand()*5.8f);
    RecordPeak();
}

void UShilnaAudioSubsystem::Motors(const TArray<FShilnaMotorSample>& Visible)
{
    if(!bAudible) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->IsLocalController()){Silence();return;}
    FVector Eye; FRotator Rotation; PC->GetPlayerViewPoint(Eye,Rotation);
    const double Now=GetWorld()->GetRealTimeSeconds();
    struct FNear { const FShilnaMotorSample* Sample; double D; };
    TArray<FNear,TInlineAllocator<4>> Best;
    if(Eye.ContainsNaN()){Silence();return;}
    for(const auto& V:Visible)
    {
        if(V.Site.ContainsNaN() || !FMath::IsFinite(V.TravelMeters)) continue;
        double D=FVector::DistSquared(Eye,V.Site);
        if(D>12500.*12500.) continue;
        for(const auto& S:Slots) if(S.Id==V.Id) D*=.90;
        int32 Index=0;
        while(Index<Best.Num() && Best[Index].D<=D) ++Index;
        if(Index>=4) continue;
        if(Best.Num()==4) Best.Pop(EAllowShrinking::No);
        Best.Insert(FNear{&V,D},Index);
    }
    for(int32 I=0;I<4;++I)
        if(Slots[I].Id!=INDEX_NONE && !Best.ContainsByPredicate([&](const FNear& A){return A.Sample->Id==Slots[I].Id;}))
            Retire(I);
    for(const auto& N:Best)
    {
        const auto& V=*N.Sample;
        int32 I=0;
        while(I<4 && Slots[I].Id!=V.Id) ++I;
        if(I==4)
        {
            for(I=0;I<4;++I) if(Slots[I].Id==INDEX_NONE &&
                (!IsValid(Voices[2*I].Get()) || !Voices[2*I]->IsPlaying()) &&
                (!IsValid(Voices[2*I+1].Get()) || !Voices[2*I+1]->IsPlaying())) break;
            if(I<4){Slots[I].Id=V.Id;Slots[I].LastTravel=V.TravelMeters;Slots[I].bTracked=V.bTracked;}
            continue; // Need two samples. Acquisition is not an engine start.
        }
        auto& S=Slots[I];
        if(S.bTracked!=V.bTracked || V.TravelMeters<S.LastTravel){Retire(I);continue;}
        for(int32 J=2*I;J<2*I+2;++J) if(IsValid(Voices[J].Get())) Voices[J]->SetWorldLocation(V.Site);
        const double Step=V.TravelMeters-S.LastTravel;
        S.LastTravel=V.TravelMeters;
        if(Step>.0005) S.LastMotion=Now;
        const bool Moving=Step>.0005 || (S.bMoving && Now-S.LastMotion<.24);
        if(!S.bPrimed || (Moving!=S.bMoving && Now>=S.SwitchAt))
        {
            if(S.bPrimed && (!Moving || S.bTracked))
            {
                const int32 Event=S.bTracked?(Moving?2:3):6;
                OneShot(Event,1,Event,V.Site,nullptr,V.Id);
            }
            S.bPrimed=true; S.bMoving=Moving; S.SwitchAt=Now+Blend;
            Loop(I,V.Site,Moving);
        }
        else
        {
            auto* C=Voices[I*2+int32(S.bMoving)].Get();
            if(Now>=S.SwitchAt && (!IsValid(C)||!C->IsPlaying()))
            {
                S.SwitchAt=Now+.50;
                Loop(I,V.Site,S.bMoving);
            }
        }
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaEffectsPreference,
    "Frontline.Shilna.Audio.EffectsPreference",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FFCShilnaEffectsPreference::RunTest(const FString&)
{
    if(!GConfig){AddError(TEXT("Missing config cache"));return false;}
    struct FReadCase { const TCHAR* Name; const TCHAR* Contents; bool Valid; int32 Expected; };
    const FReadCase ReadCases[]={
        {TEXT("missing"),TEXT("[Frontline.Shilna.Audio]\nOther=37\n"),false,100},
        {TEXT("junk"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=junk\n"),false,100},
        {TEXT("37junk"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=37junk\n"),false,100},
        {TEXT("negative"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=-1\n"),false,100},
        {TEXT("over 100"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=101\n"),false,100},
        {TEXT("duplicate"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=37\nEffectsPercent=100\n"),false,100},
        {TEXT("identical duplicate"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=0\nEffectsPercent=0\n"),false,100},
        {TEXT("true zero"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=0\n"),true,0},
        {TEXT("valid 37"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=37\n"),true,37},
        {TEXT("valid 100"),TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=100\n"),true,100}};
    for(const FReadCase& Row:ReadCases)
    {
        FConfigFile Parsed;
        Parsed.ProcessInputFileContents(FStringView(Row.Contents),TEXT("ShilnaEffectsInlineQA.ini"));
        int32 Value=100;
        const bool bValid=TryReadStandaloneEffects(Parsed,Value);
        TestEqual(FString::Printf(TEXT("Valid %s"),Row.Name),bValid,Row.Valid);
        TestEqual(FString::Printf(TEXT("Value %s"),Row.Name),bValid?Value:100,Row.Expected);
    }
    TestEqual(TEXT("Tracked muted"),ScaledGain(Rows[0].Gain,0),0.f);
    TestEqual(TEXT("Combat muted"),ScaledGain(Rows[7].Gain,0),0.f);
    TestTrue(TEXT("Tracked at 37"),FMath::IsNearlyEqual(ScaledGain(Rows[1].Gain,37),.1998f));
    TestTrue(TEXT("Combat at 37"),FMath::IsNearlyEqual(ScaledGain(Rows[7].Gain,37),.2886f));
    for(int32 Percent:{0,37,100})
    {
        const FString Ini=FConfigCacheIni::NormalizeConfigIniPath(
            FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(),TEXT("EffectsQA-"),TEXT(".ini")));
        if(IFileManager::Get().FileExists(*Ini)){AddError(TEXT("Fixture exists"));return false;}
        TestFalse(TEXT("Missing isolated branch cannot save"),PersistEffects(Ini,Percent));
        if(IFileManager::Get().FileExists(*Ini)){AddError(TEXT("Missing branch wrote a file"));return false;}
        FConfigFile Empty;
        GConfig->SetFile(Ini,&Empty);
        TestEqual(TEXT("Unset preserves bank"),ReadEffects(Ini),100);
        FConfigFile Broken;
        Broken.ProcessInputFileContents(FStringView(TEXT("[Frontline.Shilna.Audio]\nEffectsPercent=junk\nEffectsPercent=100\n")),Ini);
        GConfig->SetFile(Ini,&Broken);
        int32 Repair=INDEX_NONE;
        TestFalse(TEXT("Duplicate rejected by cache reader"),TryReadEffects(Ini,Repair));
        TestEqual(TEXT("Malformed cache falls back"),ReadEffects(Ini),100);
        TestTrue(TEXT("Explicit 100 repairs malformed cached fallback"),StoreEffects(Ini,100));
        TestTrue(TEXT("Repair leaves one decoded 100"),TryReadEffects(Ini,Repair) && Repair==100);
        TestTrue(TEXT("Set test percent in isolated cache"),StoreEffects(Ini,Percent));
        TestTrue(TEXT("Persist and verify isolated INI"),PersistEffects(Ini,Percent));
        if(FConfigBranch* Branch=GConfig->FindBranch(FName(*Ini),Ini))
        {
            const bool SavedNoSave=Branch->InMemoryFile.NoSave;
            Branch->InMemoryFile.NoSave=true;
            TestFalse(TEXT("NoSave rejects even an already matching disk value"),PersistEffects(Ini,Percent));
            Branch->InMemoryFile.NoSave=SavedNoSave;
        }
        else AddError(TEXT("Missing expected isolated cache branch"));
        GConfig->UnloadFile(Ini);
        TestTrue(TEXT("Fixture reached disk"),IFileManager::Get().FileSize(*Ini)>0);
        GConfig->LoadFile(Ini);
        TestEqual(FString::Printf(TEXT("Reload %d"),Percent),ReadEffects(Ini),Percent);
        GConfig->UnloadFile(Ini);
        IFileManager::Get().Delete(*Ini);
    }
    return !HasAnyErrors();
}
#endif
