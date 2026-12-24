#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "FCLocalLobbyAdapter.h"
#include "FCLocalResultReceipt.h"
#include "FCNetworkNext.generated.h"

class SWidget;
class UNetDriver;

// Scope: loopback travel and synthetic test milestones; never stores user data.
UCLASS()
class FRONTLINEOVERVIEW_API UFCNetworkNextSession : public UGameInstanceSubsystem {
 GENERATED_BODY()
public:
 virtual void Initialize(FSubsystemCollectionBase& Collection) override;
 virtual void Deinitialize() override;
 static UFCNetworkNextSession* Find(const UObject* Context);
 bool Host(APlayerController* PC,FText& Error);
 bool Join(APlayerController* PC,const FString& PortText,bool bResume,FText& Error);
 int32 PreferredPort() const;
 bool CanResume(const FString& PortText) const;
 bool IsTravelPending() const;
 void MarkConnected();
 void ObserveLocalResult(const FFCLocalLobbyView& View,bool bHost);
 bool HasLastLocalResult() const { return LastResult.latest()!=nullptr; }
 FText LastLocalResultText() const;
 void ObserveRestoredHQ(); // Called only after the standalone HQ widget was constructed.
 FText LastNotice;
 // Test state only; carried across this process's map changes.
 bool bGuestInitialRequested=false,bGuestSawScore=false,bGuestResumeRequested=false,bGuestResumeObserved=false;
private:
 fclocalresult::History LastResult;
 FGuid LastObservedHQ;
 FDelegateHandle FailureHandle;
 double PendingUntil=0.0;
 void OnFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Kind,const FString& Error);
};

class AFCNetworkNextController;
UCLASS()
class FRONTLINEOVERVIEW_API AFCNetworkNextMode : public AFCLocalLobbyMode {
 GENERATED_BODY()
public:
 AFCNetworkNextMode();
 virtual void InitGame(const FString& MapName,const FString& Options,FString& Error) override;
 virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error) override;
 virtual void Logout(AController* Exiting) override;
 void AcceptSignal(AFCNetworkNextController* Owner,int32 Point);
private:
 int32 HostSignal=INDEX_NONE,GuestSignal=INDEX_NONE;
 bool IsAcceptedLoopbackWorld() const;
 void RefreshSignals();
};

// Only the synthetic QA client uses this non-networked return/entry route.
UCLASS()
class FRONTLINEOVERVIEW_API AFCNetworkNextEntryMode : public AGameModeBase {
 GENERATED_BODY()
public:
 AFCNetworkNextEntryMode();
};
UCLASS()
class FRONTLINEOVERVIEW_API AFCNetworkNextController : public AFCLocalLobbyController {
 GENERATED_BODY()
public:
 virtual void BeginPlay() override;
 virtual void EndPlay(EEndPlayReason::Type Why) override;
 UFUNCTION(Server,Reliable) void ServerChooseLocalSignal(int32 Point);
 bool IsListenHost() const;
 const FFCLocalLobbyView* ReadView() const;
 void ClickReady();
 void ClickStart();
 bool ClickLeave();
private:
 TSharedPtr<SWidget> Overlay;
 FTimerHandle SmokeTimer,ResultDiscoveryTimer;
 FString PreviousObservedState;
 TWeakObjectPtr<AFCLocalLobbyState> ResultSource;
 void BindResultSource();
 void UnbindResultSource();
 UFUNCTION() void ReceiveLocalResult(const FFCLocalLobbyView& View);
 bool bHostEntered=false,bSentReady=false,bSentStart=false,bSentSignal=false,
      bHostSawMatch=false,bHostSawDrop=false,bHostSawRejoin=false,bLoggedFinish=false;
 void RunSmoke();
};

FRONTLINEOVERVIEW_API TSharedRef<SWidget> MakeFrontlineLoopbackMenu(APlayerController* Controller);

