#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "FCMatchContract.h"
#include "Engine/Texture2D.h"
#include "FCUnitMotion.h"
#include "FCShilnaLan.generated.h"

namespace ShilnaLan { struct Game; }
class SWidget;
class UStaticMeshComponent;
struct FCVehicleWreckArt;
TSharedRef<SWidget> MakeShilnaLanMenu(APlayerController* Owner, TFunction<FCMatch::Config()> ReadConfig,TFunction<FCMatch::DeckSnapshot()> ReadDeck);

USTRUCT()
struct FFCLanWreck {
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() uint8 Group=0;
    UPROPERTY() uint8 Kind=0;
    UPROPERTY() float X=0.f; // full game-space coordinate: Atnya pieces have sub-centimetre footprints
    UPROPERTY() float Y=0.f;
    UPROPERTY() int16 Yaw=0;
};
USTRUCT()
struct FFCLanPiece {
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() uint8 Seat=0;
    UPROPERTY() uint8 Kind=0;
    UPROPERTY() uint8 Group=0;
    UPROPERTY() int16 Home=-1;
    UPROPERTY() int32 CardId=-1;
    UPROPERTY() float X=0.f; // full game-space coordinate: Atnya pieces have sub-centimetre footprints
    UPROPERTY() float Y=0.f;
    UPROPERTY() int16 Yaw=0;
    UPROPERTY() int16 Health=0;
    UPROPERTY() bool bDepot=false;
    UPROPERTY() uint8 Flags=0;
    UPROPERTY() uint16 MotionCue=0;
    UPROPERTY() int16 Carrier=0;
    UPROPERTY() float DestX=0.f;
    UPROPERTY() float DestY=0.f;
};
USTRUCT()
struct FFCLanView {
    GENERATED_BODY()
    UPROPERTY() int32 Seat=-1;
    UPROPERTY() int32 Capacity=0;
    UPROPERTY() int32 MapId=INDEX_NONE; // Host-authoritative stable FCMatch::World index
    UPROPERTY() int32 HostSeat=-1;
    UPROPERTY() TArray<FString> SeatNames;
    UPROPERTY() int32 Connected=0;
    UPROPERTY() int32 Ready=0;
    UPROPERTY() bool Destruction=false;
    UPROPERTY() bool Running=false;
    UPROPERTY() bool Deployment=false;
    UPROPERTY() int32 Group=0;
    UPROPERTY() int32 DeckSlot=0;
    UPROPERTY() int32 Minutes=15;
    UPROPERTY() int32 ScoreLimit=1500;
    UPROPERTY() int32 Reserve=450;
    UPROPERTY() int32 OpenEntranceMask=0;
    UPROPERTY() FVector2D DeployMin=FVector2D::ZeroVector;
    UPROPERTY() FVector2D DeployMax=FVector2D::ZeroVector;
    UPROPERTY() TArray<uint8> CarrierStock;
    UPROPERTY() int32 ReplySerial=0;
    UPROPERTY() uint8 ReplyCode=0;
    UPROPERTY() TArray<uint8> DeckCards;
    UPROPERTY() TArray<int32> Price;
    UPROPERTY() int32 Result=0;
    UPROPERTY() uint8 FinishReason=0;
    UPROPERTY() int32 Elapsed=0;
    UPROPERTY() int32 AmberStat=-1;
    UPROPERTY() int32 TealStat=-1;
    UPROPERTY() int32 ReplayMask=0;
    UPROPERTY() int32 Round=1;
    UPROPERTY() bool bCanReplay=false;
    UPROPERTY() int32 Credits=0;
    UPROPERTY() int32 Remaining=0;
    UPROPERTY() int32 Amber=0;
    UPROPERTY() int32 Teal=0;
    UPROPERTY() TArray<uint8> FlightStock;
    UPROPERTY() TArray<uint8> Stock;
    UPROPERTY() TArray<uint8> Zones;
    UPROPERTY() TArray<FFCLanPiece> Pieces;
};

UCLASS()
class AFCLanController : public APlayerController {
    GENERATED_BODY()
public:
    AFCLanController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(Replicated) FFCLanView BoardView;
    UFUNCTION(Server,Reliable) void ServerCommand(int32 Op,const TArray<int32>& Ids,int32 TargetId,FVector2D Destination,bool bAppend);
    FCMatch::DeckSnapshot AdmissionDeck{};
    bool bLanMapDrag=false,bLanHelp=false,bLanShop=false;
    int32 LanSeenRound=INDEX_NONE,LanShopCategory=INDEX_NONE,LanSeenReply=0,LanShopPage=0,LanPickedCarrier=INDEX_NONE,LanPickedEntrance=INDEX_NONE,LanPickedCard=INDEX_NONE;
    FString LanNotice; double LanNoticeUntil=0.;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> LanMapTexture;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> ReserveAtlas;
    TSharedPtr<struct FFCMeadow> Meadow;
    TSharedPtr<struct FFCWingHUD> WingHUD;
    bool bAtlasTried=false;
    int32 Budget=8;
    bool Screen(const FFCLanPiece& Piece,FVector2D& Pixel) const;
    TArray<int32> Selected;
    TArray<int32> Squads[10];
    FVector2D DragStart{},Mouse{};
    bool Dragging=false,Centered=false,ConfirmExit=false;
    int32 Formation=0;
    FVector Center=FVector::ZeroVector;
    double Zoom=2400,Heading=0,LanZoomTarget=2400,LanTilt=52; bool bLanOrbitHeld=false;
    TMap<int32,TWeakObjectPtr<UStaticMeshComponent>> Models; TMap<int32,FBox2D> LanPlateHit; FIntPoint LanPlateViewport{}; uint64 LanPlateFrame=0; TMap<int32,FCUnitMotion::Observation> LanVisualFlash;
    // Reliable append-only scenery batches go only to this owning connection, never to the live-unit UI.
    UFUNCTION(Client,Reliable) void ClientWreckBatch(int32 Round,const TArray<FFCLanWreck>& Batch);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    int32 ServerWreckRound=INDEX_NONE,PendingWreckRound=INDEX_NONE,WreckDrawRound=INDEX_NONE;
    TSet<int32> ServerWreckSent,ServerWreckExamined;
    double ServerWreckNextSurvey=0.;
    TArray<FFCLanWreck> PendingWrecks;
    TWeakObjectPtr<UStaticMeshComponent> WreckGround;
    TSharedPtr<FCVehicleWreckArt> WreckScenery;
    std::optional<FCMatch::World> VerifiedMap() const;
    void UpdateWreckScenery();
    void UpdateModels(float Seconds);
};

UCLASS()
class AFCLanMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AFCLanMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
    virtual FString InitNewPlayer(APlayerController* PC,const FUniqueNetIdRepl& Id,const FString& Options,const FString& Portal) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
    TSharedPtr<ShilnaLan::Game> Session;
    FCMatch::DeckSnapshot HostDeck{}; FString LanCatalogFingerprint;
    bool BindBoardGeometry();
    TWeakObjectPtr<AFCLanController> Seats[8];
    double Accumulated=0;
};

UCLASS()
class AFCLanHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
