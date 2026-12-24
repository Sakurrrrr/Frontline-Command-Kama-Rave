#pragma once
#include "CoreMinimal.h"
#include "FCOverview.h"
#include "FCObjectiveLoopComponent.h"
#include "FCLocalLobbyCore.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "FCLocalLobbyAdapter.generated.h"

UENUM(BlueprintType)
enum class EFCLocalLobbyPhase : uint8 { Lobby, Match, Finished };
UENUM(BlueprintType)
enum class EFCLocalLobbyEnd : uint8 { None, MatchComplete, GuestTimeout };

USTRUCT(BlueprintType)
struct FFCLocalLobbyView {
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) EFCLocalLobbyPhase Phase=EFCLocalLobbyPhase::Lobby;
 UPROPERTY(BlueprintReadOnly) EFCLocalLobbyEnd Ending=EFCLocalLobbyEnd::None;
 UPROPERTY(BlueprintReadOnly) bool bHostReady=false;
 UPROPERTY(BlueprintReadOnly) bool bGuestConnected=false;
 UPROPERTY(BlueprintReadOnly) bool bGuestReady=false;
 UPROPERTY(BlueprintReadOnly) bool bGuestReserved=false;
 UPROPERTY(BlueprintReadOnly) int32 GraceSeconds=0;
 UPROPERTY(BlueprintReadOnly) int32 MatchSeconds=0;
 UPROPERTY(BlueprintReadOnly) int32 AmberScore=0;
 UPROPERTY(BlueprintReadOnly) int32 TealScore=0;
 // An opaque match identity (not a join/resume credential), generated once by the server.
 UPROPERTY(BlueprintReadOnly) FGuid MatchId;
 UPROPERTY(BlueprintReadOnly) EFCObjectiveSide MatchWinner=EFCObjectiveSide::None;
 UPROPERTY(BlueprintReadOnly) EFCObjectiveFinish MatchFinish=EFCObjectiveFinish::None;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFCLocalLobbyViewChanged, const FFCLocalLobbyView&, View);
UCLASS()
class FRONTLINEOVERVIEW_API AFCLocalLobbyState : public AGameStateBase {
 GENERATED_BODY()
public:
 UPROPERTY(ReplicatedUsing=OnRep_View, BlueprintReadOnly, Category="Frontline|Local lobby") FFCLocalLobbyView View;
 UPROPERTY(BlueprintAssignable, Category="Frontline|Local lobby") FFCLocalLobbyViewChanged OnViewChanged;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
 void UpdateFromServer(const FFCLocalLobbyView& NewView);
protected:
 UFUNCTION() void OnRep_View();
};

// Session-local storage only; no credential is saved or replicated to other controllers.
UCLASS()
class FRONTLINEOVERVIEW_API UFCLocalLobbyClient : public UGameInstanceSubsystem {
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable, Category="Frontline|Local lobby")
 bool HostLoopbackLobby(FName Level);
 UFUNCTION(BlueprintCallable, Category="Frontline|Local lobby")
 bool JoinLoopbackLobby(int32 Port, bool bResume);
 void ReceiveCredential(FGuid Value);
 // Memory-only client navigation metadata, never serialized or replicated.
 int32 GetPreferredLoopbackPort() const { return LastPort; }
 bool CanResumeOnLoopbackPort(int32 Port) const {
  return Port>=1024&&Port<=65535&&Port==LastPort&&Credential.IsValid();
 }
private:
 int32 LastPort=0;
 FGuid Credential;
};

UCLASS()
class FRONTLINEOVERVIEW_API AFCLocalLobbyController : public APlayerController {
 GENERATED_BODY()
public:
 UFUNCTION(Server,Reliable,BlueprintCallable,Category="Frontline|Local lobby") void ServerSetLocalReady(bool bReady);
 UFUNCTION(Server,Reliable,BlueprintCallable,Category="Frontline|Local lobby") void ServerStartLocalMatch();
 UFUNCTION(Client,Reliable) void ClientReceiveLocalCredential(FGuid Credential);
};

// Opt-in match mode. Never install this as the generic application-wide default.
UCLASS()
class FRONTLINEOVERVIEW_API AFCLocalLobbyMode : public AFCOverviewGameMode {
 GENERATED_BODY()
public:
 AFCLocalLobbyMode();
 virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error) override;
 virtual APlayerController* Login(UPlayer* NewPlayer,ENetRole RemoteRole,const FString& Portal,const FString& Options,const FUniqueNetIdRepl& Id,FString& Error) override;
 virtual void PostLogin(APlayerController* PC) override;
 virtual void Logout(AController* Exiting) override;
 UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category="Frontline|Local lobby")
 bool SetLocalObjectivePresence(int32 Objective, bool bAmber, bool bTeal);
 void SetReadyFrom(AFCLocalLobbyController* PC,bool bReady);
 void StartFrom(AFCLocalLobbyController* PC);
protected:
 virtual void BeginPlay() override;
private:
 fclobby::Lobby Lobby;
 TMap<TWeakObjectPtr<APlayerController>,fclobby::Lease> Leases;
 TMap<TWeakObjectPtr<APlayerController>,FGuid> PendingCredentials;
 FTimerHandle GraceTimer;
 FFCLocalLobbyView LastMatch;
 bool bHostAssigned=false;
 void AdvanceGrace();
 void Publish();
 UFUNCTION()
 void OnMatchClock(int32 Elapsed,int32 Remaining,int32 AmberScore,int32 TealScore);
 UFUNCTION()
 void OnObjectiveLoopEnd(EFCObjectiveSide Winner,EFCObjectiveFinish Reason);
};

