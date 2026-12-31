#include "FCShilnaLan.h"
#include "FCMatchLaunch.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCBoardRoadLoader.h"
#include "FCAuthoredMap.h"
#include "FCShilnaLanRules.h"
#include "FCVehicleWreckKnowledge.h"
#include "FCShilnaLanProtocol.h"
#include "FCBoardCatalogLoader.h"
#include "FCShilnaStartAnchors.h"
#include "FCShilnaLanVisualAsset.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "CollisionQueryParams.h"
#include "FCShilnaFormationTravel.h"
#include "FCShilnaHome.h"
#include "FCShilnaHomeEntry.h"
#include "FCShilnaHomeZone.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
#include "HAL/PlatformTime.h"
#include "Misc/PackageName.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
THIRD_PARTY_INCLUDES_END
#include "FCShilnaLanAddress.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace {
bool FCPrivateIP(const FString& IP){
    TArray<FString> Parts;
    IP.ParseIntoArray(Parts,TEXT("."),false);
    if(Parts.Num()!=4)return false;
    for(const FString& Part:Parts){
        if(Part.IsEmpty()||Part.Len()>3)return false;
        int32 Value=FCString::Atoi(*Part);
        if(Value<0||Value>255||Part!=FString::FromInt(Value))return false;
    }
    const int32 A=FCString::Atoi(*Parts[0]),B=FCString::Atoi(*Parts[1]);
    if(IP==TEXT("127.0.0.1"))return true;
#if PLATFORM_WINDOWS
    return FCShilnaLanAddress::Available(static_cast<uint8>(A),static_cast<uint8>(B),
        static_cast<uint8>(FCString::Atoi(*Parts[2])),static_cast<uint8>(FCString::Atoi(*Parts[3])));
#else
    return A==10||(A==192&&B==168)||(A==172&&B>=16&&B<=31);
#endif
}
bool FCReadInt(const FString& Value,int& Out){
    if(Value.IsEmpty()||Value.Len()>8)return false;
    for(TCHAR Ch:Value)if(Ch<TEXT('0')||Ch>TEXT('9'))return false;
    Out=FCString::Atoi(*Value);return Value==FString::FromInt(Out);
}
bool FCReadDeck(const FString& Options,FCMatch::DeckSnapshot& D){
    int Group=-1,Slot=-1;
    if(!FCReadInt(UGameplayStatics::ParseOption(Options,TEXT("FCLanGroup")),Group)||
       !FCReadInt(UGameplayStatics::ParseOption(Options,TEXT("FCLanSlot")),Slot))return false;
    const auto Raw=UGameplayStatics::ParseOption(Options,TEXT("FCLanCards"));
    if(Raw.Len()>int(FCLanProtocol::MaxDeckText))return false;
    return FCLanProtocol::ParseDeck(Group,Slot,std::string_view(TCHAR_TO_UTF8(*Raw)),D);
}
FString FCLoadedCatalogFingerprint(const FCCatalogData::Table& Cards,const FCCatalogData::Table& HQ){
    for(auto Map:FCMatch::SelectableWorlds){
        const FString Package=UTF8_TO_TCHAR(std::string(FCMatch::Worlds[FCMatch::Index(Map)].Package).c_str());
        if(!FPackageName::DoesPackageExist(Package))return FString();
    }
    const auto H=FCLanProtocol::Fingerprint(Cards,HQ);
    return H?FString(UTF8_TO_TCHAR(H->c_str())):FString();
}
FString FCReadCatalogFingerprint(){
    return FCLoadedCatalogFingerprint(
        FCBoardCatalogLoader::LoadBoardCatalog(TEXT("ue-cards.csv"),false),
        FCBoardCatalogLoader::LoadBoardCatalog(TEXT("ue-hq.csv"),true));
}
FString FCLanHandshakeOptions(const FString& Fingerprint){
    return FString::Printf(TEXT("?FCLan=%d?FCLanCatalog=%s"),FCLanProtocol::Version,*Fingerprint);
}
bool FCCompatibleLan(const FString& Options,const FString& Expected){
    const FString Version=UGameplayStatics::ParseOption(Options,TEXT("FCLan"));
    const FString Fingerprint=UGameplayStatics::ParseOption(Options,TEXT("FCLanCatalog"));
    if(Version.Len()!=1||Fingerprint.Len()!=16||Expected.Len()!=16)return false;
    return FCLanProtocol::Compatible(TCHAR_TO_UTF8(*Version),TCHAR_TO_UTF8(*Fingerprint),TCHAR_TO_UTF8(*Expected));
}
FString FCWriteDeck(const FCMatch::DeckSnapshot& D){
    if(!FCMenu::Index(D.Group,FCMenu::Groups)||!FCMenu::Index(D.Slot,FCMenu::Slots)||
       FCMenu::Validate(D.Items)!=FCMenu::Reject::None)return {};
    FString Out=FString::Printf(TEXT("?FCLanGroup=%d?FCLanSlot=%d?FCLanCards="),D.Group,D.Slot);
    for(size_t I=0;I<D.Items.size();++I){if(I)Out+=TEXT("-");Out+=FString::FromInt(D.Items[I]);}
    return Out;
}
}
TSharedRef<SWidget> MakeShilnaLanMenu(APlayerController* Owner,TFunction<FCMatch::Config()> ReadConfig,
                                     TFunction<FCMatch::DeckSnapshot()> ReadDeck){
    TWeakObjectPtr<APlayerController> PC=Owner;
    const auto Status=MakeShared<FString>();
    auto Host=[PC,ReadConfig,ReadDeck,Status](){
        return SNew(SButton).Text(FText::FromString(TEXT("Создать лобби"))).OnClicked_Lambda([PC,ReadConfig,ReadDeck,Status](){
            if(!PC.IsValid()||!ReadConfig||!ReadDeck)return FReply::Handled();
            const auto C=ReadConfig(); const auto D=ReadDeck();
            const auto Launch=FCMatchLaunch::Prepare(C,D);
            if(!Launch){*Status=TEXT("Проверьте карту, правила и выбранную колоду.");return FReply::Handled();}
            const FString Digest=FCReadCatalogFingerprint();const FString DeckOptions=FCWriteDeck(D);
            if(Digest.IsEmpty()||DeckOptions.IsEmpty()){*Status=TEXT("Каталог или колода повреждены. Нужна полная сборка игры.");return FReply::Handled();}
            FString Opt=FString(TEXT("listen?game=/Script/FrontlineOverview.FCLanMode?"))+UTF8_TO_TCHAR(Launch->Options.c_str())+FCLanHandshakeOptions(Digest)+DeckOptions;
            const FString Package=UTF8_TO_TCHAR(std::string(Launch->Environment.Package).c_str());
            if(!FPackageName::DoesPackageExist(Package)){*Status=TEXT("Selected map is not installed");return FReply::Handled();}
            Status->Reset();
            UGameplayStatics::OpenLevel(PC.Get(),FName(*Package),true,Opt);
            return FReply::Handled();
        });
    };
    TSharedRef<SEditableTextBox> IP=SNew(SEditableTextBox).HintText(FText::FromString(TEXT("IPv4 хоста в локальной сети или VPN (без порта)")));
    return SNew(SVerticalBox)
    +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("ШИЛЬНА   /   ЛОКАЛЬНАЯ СЕТЬ   •   1×1 – 4×4")))]
    +SVerticalBox::Slot().AutoHeight().Padding(0,5)[SNew(STextBlock).Text_Lambda([Status](){return FText::FromString(*Status);}).AutoWrapText(true)]
    +SVerticalBox::Slot().AutoHeight().Padding(0,5)[Host()]
    +SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[IP]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(FText::FromString(TEXT("Подключиться")))
            // Only the visual button state is cached. Click and server admission always check the current route.
            .IsEnabled_Lambda([IP, Last=FString(), Next=0.0, Allowed=false]() mutable {
                const FString Candidate=IP->GetText().ToString().TrimStartAndEnd();
                const double Now=FPlatformTime::Seconds();
                if(Candidate!=Last||Now>=Next){
                    Last=Candidate;Next=Now+1.0;Allowed=FCPrivateIP(Candidate);
                }
                return Allowed;
            })
            .OnClicked_Lambda([PC,IP,ReadDeck,Status](){
                FString Address=IP->GetText().ToString().TrimStartAndEnd();
                const FString DeckOptions=ReadDeck?FCWriteDeck(ReadDeck()):FString();
                if(!PC.IsValid()||!FCPrivateIP(Address))return FReply::Handled();
                const FString Digest=FCReadCatalogFingerprint();
                if(Digest.IsEmpty()||DeckOptions.IsEmpty()){*Status=TEXT("Каталог или колода повреждены. Нужна полная сборка игры.");return FReply::Handled();}
                Status->Reset();PC->ClientTravel(Address+TEXT(":7777")+FCLanHandshakeOptions(Digest)+DeckOptions,TRAVEL_Absolute);
                return FReply::Handled();
            })]];
}

AFCLanMode::AFCLanMode(){
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
    DefaultPawnClass=nullptr;
    bStartPlayersAsSpectators=true;
    SpectatorClass=nullptr;
    PlayerControllerClass=AFCLanController::StaticClass();
    HUDClass=AFCLanHUD::StaticClass();
}
void AFCLanMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage){
    Super::InitGame(MapName,Options,ErrorMessage);
    const auto Cards=FCBoardCatalogLoader::LoadBoardCatalog(TEXT("ue-cards.csv"),false);
    const auto HQ=FCBoardCatalogLoader::LoadBoardCatalog(TEXT("ue-hq.csv"),true);
    LanCatalogFingerprint=FCLoadedCatalogFingerprint(Cards,HQ);
    if(!FCCompatibleLan(Options,LanCatalogFingerprint)){ErrorMessage=TEXT("Несовместимая версия LAN или каталога");Session.Reset();return;}
    Session=MakeShared<ShilnaLan::Game>();
    FCMatch::Config C;int Rule=-1,Side=-1;
    const auto MapField=UGameplayStatics::ParseOption(Options,TEXT("FCWorldId"));
    const auto W=FCMatch::WorldFromId(TCHAR_TO_UTF8(*MapField));
    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
    const auto Actual=Env?FCMatch::PlayableWorldFromPackage(Env->Package):std::nullopt;
    if(!W||!Actual||*W!=*Actual||!FCMatch::Playable(*W)){
        ErrorMessage=TEXT("Invalid LAN map configuration");Session.Reset();return;
    }
    C.Map=*W;
    auto Read=[&](const TCHAR* Key,int& N){return FCReadInt(UGameplayStatics::ParseOption(Options,Key),N);};
    if(UGameplayStatics::HasOption(Options,TEXT("FCMode"))){
        const auto Parsed=FCMatchLaunch::ReadHostOptions(TCHAR_TO_UTF8(*Options),Env->Package);
        if(!Parsed||!FCReadDeck(Options,HostDeck)||!FCMatch::Matches(*Parsed,HostDeck)){
            ErrorMessage=TEXT("Invalid shared match configuration");Session.Reset();return;
        }
        C=*Parsed;
    } else { // Compatibility for pre-refactor host travel/bookmarks (v6). No wire changes.
    if(!Read(TEXT("FCRule"),Rule)||!Read(TEXT("FCMinutes"),C.Minutes)||!Read(TEXT("FCLimit"),C.Limit)||
       !Read(TEXT("FCReserve"),C.StartingReserve)||!Read(TEXT("FCSide"),Side)||!FCReadDeck(Options,HostDeck)){
        ErrorMessage=TEXT("Invalid LAN match configuration");Session.Reset();return;
    }
    C.Human=static_cast<FCMatch::Side>(Side);C.Rule=static_cast<FCMatch::Mode>(Rule);
    C.DeckGroup=HostDeck.Group;C.DeckSlot=HostDeck.Slot;
    }
    if(!Session->configure(C,Cards,HQ)){
        ErrorMessage=TEXT("LAN roster or rules unavailable");Session.Reset();return;
    }
    if(Env&&Env->Board==FCAuthoredMap::ForWorld(C.Map))FCBoardRoadLoader::Load(Env->Board);
}
bool AFCLanMode::BindBoardGeometry(){
    if(!Session||!GetWorld())return false;
    const FCAuthoredMap::Scoped MapScope(Session->options.Map);
    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
    const auto Actual=Env?FCMatch::PlayableWorldFromPackage(Env->Package):std::nullopt;
    if(!Actual||*Actual!=Session->options.Map)return false;
    const AActor* Starts[2]{};
    if(!FCShilnaStartAnchors::Find(GetWorld(),Starts))return false;
    for(int s=0;s<2;++s){auto v=Starts[s]->GetActorLocation();const ShilnaLan::Point P{v.X,v.Y};
        if(!ShilnaLan::Order::Fits(P,Session->board()))return false;
        if(Session->options.Map==FCMatch::World::Atnya){
            const auto Expected=ShilnaLan::Base(s);
            if(ShilnaLan::Order::Length(ShilnaLan::Order::Sub(P,Expected))>1.)return false;
        }
        Session->anchors[s]=P;
    }
    UStaticMeshComponent* Ground=nullptr;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)if(It->ActorHasTag(FName(TEXT("Frontline.Shilna.ScaledGround")))){
        if(Ground)return false;Ground=It->GetStaticMeshComponent();
    }
    if(!IsValid(Ground)||!Ground->GetStaticMesh())return false;
    TWeakObjectPtr<UStaticMeshComponent> Relief=Ground;
    TWeakObjectPtr<UWorld> World=GetWorld();
    Session->worldClear=[Relief,World](ShilnaLan::Point p,ShilnaLan::Game::FootShape f){
        if(!Relief.IsValid()||!World.IsValid())return false;
        FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(ShilnaLanDeployment),true);
        if(!Relief->LineTraceComponent(Hit,FVector(p.X,p.Y,1400.),FVector(p.X,p.Y,-1400.),Query))return false;
        return !World->OverlapAnyTestByObjectType(FVector(p.X,p.Y,Hit.ImpactPoint.Z+f.height+3.),FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(f.half.X,f.half.Y,f.height)),Query);
    };
    Session->readFoot=[Cache=TMap<FIntPoint,ShilnaLan::Game::FootShape>()](int Group,int Local)mutable{
        // Shared HQ identity can use a country's own visual footprint. Never alias different (group,local) pairs.
        const FIntPoint Key(Group,Local);if(auto* Foot=Cache.Find(Key))return *Foot;
        const double K=FCAuthoredMap::Scale();ShilnaLan::Game::FootShape F{{14.*K,14.*K},10.*K};
        if(auto* M=FCLanAsset::Mesh(Group,Local)){
            const FBox B=M->GetBoundingBox();const double S=FCShilnaFigureScale::ForMap(); // Game pieces are centred on their model XY; the smaller truck retains full clearance.
            if(B.IsValid){F.half.X=FMath::Max(6.*K,S*B.GetExtent().X);
                F.half.Y=FMath::Max(6.*K,S*B.GetExtent().Y);
                F.height=FMath::Max(5.*K,S*B.GetExtent().Z);}
        }
        Cache.Add(Key,F);return F;
    };
    return true;
}
void AFCLanMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage){
    Super::PreLogin(Options,Address,UniqueId,ErrorMessage);
    if(!ErrorMessage.IsEmpty())return;
    FString IP,Port;
    if(!Address.Split(TEXT(":"),&IP,&Port))IP=Address;
    if(!FCPrivateIP(IP))ErrorMessage=TEXT("LAN only");
    else if(!FCCompatibleLan(Options,LanCatalogFingerprint))ErrorMessage=TEXT("Несовместимая версия LAN или каталога. Установите одинаковую сборку игры.");
    else if(!Session||Session->deployment||Session->running||Session->seatsFull())ErrorMessage=TEXT("Match locked");
    else{FCMatch::DeckSnapshot D;if(!FCReadDeck(Options,D))ErrorMessage=TEXT("Invalid LAN deck");}
}
FString AFCLanMode::InitNewPlayer(APlayerController* PC,const FUniqueNetIdRepl& Id,const FString& Options,const FString& Portal){
    const auto Err=Super::InitNewPlayer(PC,Id,Options,Portal);
    if(!Err.IsEmpty())return Err;
    auto* P=Cast<AFCLanController>(PC);if(!P||!Session)return TEXT("Invalid LAN player");
    if(P->IsLocalController()){P->AdmissionDeck=HostDeck;return {};}
    if(!FCCompatibleLan(Options,LanCatalogFingerprint))return TEXT("Несовместимый каталог LAN");
    return FCReadDeck(Options,P->AdmissionDeck)?FString():FString(TEXT("Invalid LAN deck"));
}
void AFCLanMode::PostLogin(APlayerController* NewPlayer){
    Super::PostLogin(NewPlayer);
    auto* PC=Cast<AFCLanController>(NewPlayer);
    if(!PC||!Session)return;
    const int I=Session->join(PC->IsLocalController());
    if(I>=0&&Session->setDeck(I,PC->AdmissionDeck.Group,PC->AdmissionDeck.Slot,PC->AdmissionDeck.Items)){
        Seats[I]=PC;
        PC->BoardView.Seat=I;
        PC->BoardView.MapId=FCMatch::Index(Session->options.Map);
        return;
    }
    if(I>=0)Session->leave(I);
    PC->ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("Нет свободных мест")));
}
void AFCLanMode::Logout(AController* Exiting){
    if(Session&&Cast<AFCLanController>(Exiting))for(int I=0;I<Session->slots;++I)if(Seats[I]==Cast<AFCLanController>(Exiting)){
        Session->leave(I);Seats[I].Reset();
    }
    Super::Logout(Exiting);
}
void AFCLanController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AFCLanController,BoardView,COND_OwnerOnly);
}
void AFCLanController::ServerCommand_Implementation(int32 Op,const TArray<int32>& Ids,int32 TargetId,FVector2D Destination,bool bAppend){
    using namespace ShilnaLan;
    auto* GM=GetWorld()->GetAuthGameMode<AFCLanMode>();
    int S=BoardView.Seat;
    if(!GM||!GM->Session||S<0||S>=GM->Session->slots||GM->Seats[S].Get()!=this||Budget<=0)return;
    --Budget;
    auto& G=*GM->Session;
    const FCAuthoredMap::Scoped MapScope(G.options.Map);
    auto Reply=[&](bool Ok){BoardView.ReplyCode=Ok?1:2;BoardView.ReplySerial=BoardView.ReplySerial==MAX_int32?1:BoardView.ReplySerial+1;};
    // Deck capacity and gameplay order limit remain independent of the expanded roster size.
    if(Ids.Num()>int(FCLanProtocol::MaxUnitOrderIds)||(Op==SetDeck&&Ids.Num()>int(FCLanProtocol::MaxDeckCards))){Reply(false);return;}
    if(Op==Rematch){Reply(G.voteRematch(S));return;}
    if(G.result)return;
    if(Op==LaunchPlane){Reply(Ids.IsEmpty()&&G.launch(S,TargetId));return;}
    if(Op==Buy){
        if(Ids.Num()>2){Reply(false);return;}
        Reply(G.spawn(S,TargetId,Ids.Num()>0?Ids[0]:-1,Ids.Num()>1?Ids[1]:-1));return;
    }
    if(!G.running){
        if(Op==ShilnaLan::Ready){G.ready^=1<<S;return;}
        if(Op==Place){
            std::vector<int> Pick;for(int Id:Ids)Pick.push_back(Id);
            Reply(G.place(S,Pick,{Destination.X,Destination.Y}));return;
        }
        if(Op==SetDeck){
            if(!FMath::IsFinite(Destination.X)||Destination.X<0||Destination.X>=FCMenu::Slots||
               Destination.X!=FMath::FloorToDouble(Destination.X)){Reply(false);return;}
            std::vector<int> Cards;for(int Id:Ids)Cards.push_back(Id);
            Reply(G.setDeck(S,TargetId,int(Destination.X),Cards));return;
        }
        if(Op==SwitchTeam||Op==ChooseSeat){
            const int Next=Op==SwitchTeam?G.freeSeat(1-(S&1)):TargetId;
            if(G.relocate(S,Next)){GM->Seats[S].Reset();GM->Seats[Next]=this;BoardView.Seat=Next;}
        }
        if(Op==ShilnaLan::Start){const bool CanBind=S==G.host&&ShilnaLan::CanLaunch(G.connected,G.ready);
            Reply(CanBind&&(G.deployment||GM->BindBoardGeometry())&&G.begin(S));}
        return;
    }
    Point CenterPoint{Destination.X,Destination.Y};
    if(!Order::Fits(CenterPoint,G.board()))return;
    TSet<int32> Unique;
    for(int Id:Ids){
        auto* U=G.find(Id);
        if(!U||U->seat!=S||!U->active()||Unique.Contains(Id))return;
        Unique.Add(Id);
    }
    if(Op==Enter){
        const int House=FCShilnaHomeZone::Lookup(Destination);
        if(House<0){Reply(false);return;}
        const auto Members=FCShilnaHome::Members(FCShilnaHome::At(House).Group);
        bool assigned=false;
        for(int Id:Ids){auto* U=G.find(Id);if(!U||!FCInfantryTransportCatalog::IsRiderLocal(U->type))continue;
            const FVector2D From(U->pos.X,U->pos.Y);
            auto Vacant=[&](int H){for(const auto& V:G.units)if(V.id!=Id&&V.hp.Active()&&(V.house==H||V.enter==H))return false;return true;};
            auto Dist2=[&](int H){const auto& F=FCShilnaHome::At(H);return FVector2D::DistSquared(From,{F.X,F.Y});};
            int Chosen=FCShilnaHomeEntry::SelectRoom(House,Members,Vacant,Dist2,[&](int H){
                const auto& F=FCShilnaHome::At(H);const FVector2D Preferred=FCShilnaHome::Door(H,From);
                auto Reach=[&](FVector2D D){const Point P{D.X,D.Y};return FCShilnaWater::OnDryLand(P)&&G.issue(S,Id,Enter,0,P,false,H);};
                if(Reach(Preferred))return true;
                return FCShilnaHomeEntry::VisitFacadeDoors(F.HX,F.HY,[&](double A,double B){
                    const FVector2D Candidate(F.X+A*F.C-B*F.S,F.Y+A*F.S+B*F.C);
                    return FVector2D::DistSquared(Candidate,Preferred)>.0001&&Reach(Candidate);
                });
            });
            assigned|=Chosen>=0;
        }
        Reply(assigned);return;
    }
    const auto Pattern=Order::Pattern(FMath::Clamp(TargetId,0,2));
    const auto Slot=[&](int I){return Order::Target(I,Ids.Num(),CenterPoint,G.board(),Pattern,FCShilnaDrivingRecovery::FormationSpacing*FCAuthoredMap::Scale());};
    TArray<int32> SlotForUnit;
    if(Ids.Num()>1 && (Op==ShilnaLan::Move||Op==March||Op==Reverse||Op==AttackMove)){
        SlotForUnit.SetNumUninitialized(Ids.Num());
        TArray<int32> Ground;
        std::vector<Point> From,Slots;
        for(int I=0;I<Ids.Num();++I){
            SlotForUnit[I]=I;
            const auto* U=G.find(Ids[I]); // same validated selection, server-side only
            if(U->card().bAir)continue;
            Ground.Add(I);
            From.push_back(FCShilnaFormationTravel::ApproachOrigin(U->pos,U->path,bAppend));
            Slots.push_back(Slot(I));
        }
        const auto Assigned=FCShilnaFormationTravel::Assign(From,Slots);
        for(int32 I=0;I<Ground.Num();++I)SlotForUnit[Ground[I]]=Ground[static_cast<int32>(Assigned[I])];
    }
    const bool Moving=Op==ShilnaLan::Move||Op==March||Op==Reverse||Op==AttackMove;
    bool Accepted=false;
    std::vector<Point> Claimed;
    const auto FreeSlot=[&](Point P){return FCShilnaFormationTravel::SlotFree(P,Claimed,FCAuthoredMap::Scale());};
    for(int I=0;I<Ids.Num();++I){
        auto* U=G.find(Ids[I]);
        const bool Ground=!U->card().bAir;
        if(Moving&&Ground&&!FCShilnaWater::OnDryLand(CenterPoint))continue;
        auto P=Slot(SlotForUnit.IsEmpty()?I:SlotForUnit[I]);
        const auto* Form=Moving&&Ground&&Ids.Num()>1?&CenterPoint:nullptr;
        const bool Ok=G.issue(S,Ids[I],Op,TargetId,P,bAppend,-1,Form,FreeSlot);
        if(Ok&&Moving&&Ground&&U->path.Count)Claimed.push_back(U->path.Destination().Pos);
        Accepted|=Ok;
    }
    if(Moving)Reply(Accepted);
}

void AFCLanMode::Tick(float DeltaSeconds){
    Super::Tick(DeltaSeconds);
    if(!Session)return;
    auto& G=*Session;
    const FCAuthoredMap::Scoped MapScope(G.options.Map);
    Accumulated+=FMath::Min(DeltaSeconds,.5f);
    if(Accumulated<.1)return;
    while(Accumulated>=.1){Accumulated-=.1;G.tick();}
    const auto& Score=G.ledger.snapshot();
    TArray<FString> Names;
    if(!G.running){
        Names.SetNum(G.slots);
        for(int I=0;I<G.slots;++I)if(auto* Member=Seats[I].Get()){
            if(const auto* PS=Member->GetPlayerState<APlayerState>()){
                Names[I]=PS->GetPlayerName().Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(" ")).Replace(TEXT("\t"),TEXT(" ")).Left(14);
            }
        }
    }
    for(int S=0;S<G.slots;++S)if(auto* PC=Seats[S].Get()){
        PC->Budget=FMath::Min(8,PC->Budget+2);
        auto& V=PC->BoardView;
        V.HostSeat=G.host;V.SeatNames=Names;V.MapId=FCMatch::Index(G.options.Map);
        V.Capacity=G.slots;V.Connected=G.connected;V.Ready=G.ready;
        const auto Z=G.setupBounds(S);V.DeployMin=FVector2D(Z.Min.X,Z.Min.Y);V.DeployMax=FVector2D(Z.Max.X,Z.Max.Y);
        V.OpenEntranceMask=0;for(int Slot=0;Slot<FCShilnaReserve::SlotCount();++Slot){const int Area=FCShilnaReserve::AreaFor(Slot);if(Area>=0&&G.entranceOpen(S,Area))V.OpenEntranceMask|=1<<Area;}
        V.Destruction=G.destruction;V.Running=G.running;V.Deployment=G.deployment;V.Result=G.result;
        V.Round=G.round;V.ReplayMask=G.replayVotes;V.bCanReplay=G.canReplay();V.FinishReason=uint8(G.finishReason());V.Elapsed=int(Score.elapsed);G.finishStats(V.AmberStat,V.TealStat);
        V.Minutes=G.options.Minutes;V.ScoreLimit=G.options.Limit;V.Reserve=G.options.StartingReserve;
        const auto& Selection=G.selections[S];V.Group=Selection.Group;V.DeckSlot=Selection.Slot;
        V.DeckCards.Reset();for(int Local:Selection.Items)if(FCMenu::Known(Local)&&FCLanProtocol::Identity(Selection.Group,Local,FCCombatCatalog::StableCardId(Selection.Group,Local)))V.DeckCards.Add(uint8(Local));
        V.Amber=int32(Score.amberScore);V.Teal=int32(Score.tealScore);V.Remaining=G.running?int32(Score.remaining):G.options.Minutes*60;
        V.Credits=G.wallets[S].BalanceMilli(G.WalletSide)/FCSoloTreasury::Scale;
        V.FlightStock.SetNumZeroed(ShilnaLan::LocalCapacity);
        V.CarrierStock.SetNumZeroed(ShilnaLan::LocalCapacity);V.Stock.SetNumZeroed(ShilnaLan::LocalCapacity);V.Price.SetNumZeroed(ShilnaLan::LocalCapacity);V.Zones.Reset();V.Pieces.Reset();
        for(int Local=0;Local<ShilnaLan::LocalCapacity;++Local){
            V.FlightStock[Local]=uint8(G.hangars[S].Count(Local));
            const auto A=G.availability(S,Local);V.CarrierStock[Local]=FCInfantryTransportCatalog::IsPairedCarrierLocal(Local)?uint8(A.Stock):0;V.Stock[Local]=G.listed(S,Local)?uint8(A.Stock):0;V.Price[Local]=G.listed(S,Local)?A.Price:0;
        }
        for(int I=0;I<ShilnaLan::Area::MapCount();++I)V.Zones.Add(uint8(G.zones[I]));
        static_assert(ShilnaLan::Score::MaxTokens<=32767, "LAN rider references must fit int16");
        if(PC->ServerWreckRound!=G.round){PC->ServerWreckRound=G.round;PC->ServerWreckSent.Reset();PC->ServerWreckExamined.Reset();PC->ServerWreckNextSurvey=0.;}
        const double Now=GetWorld()->GetTimeSeconds();
        const bool SurveyWrecks=Now>=PC->ServerWreckNextSurvey;
        if(SurveyWrecks)PC->ServerWreckNextSurvey=Now+1.;
        TArray<FFCLanWreck> NewlySeen;
        for(auto& U:G.units){
            if(!U.hp.Active()&&NewlySeen.Num()<24&&!PC->ServerWreckSent.Contains(U.id)&&
                (SurveyWrecks||!PC->ServerWreckExamined.Contains(U.id))){
                PC->ServerWreckExamined.Add(U.id);
                if(FCVehicleWreckKnowledge::CanSend(G,S,U)){
                    auto& D=NewlySeen.AddDefaulted_GetRef();D.Id=U.id;D.Group=uint8(G.selections[U.seat].Group);D.Kind=uint8(U.type);
                    D.X=float(U.pos.X);D.Y=float(U.pos.Y);D.Yaw=int16(U.yaw);PC->ServerWreckSent.Add(U.id);
                }
            }
            if(U.seat<0||U.seat>=ShilnaLan::SeatCount||!FCLanProtocol::Identity(G.selections[U.seat].Group,U.type,U.cardId)||!G.visible(S,U))continue;
            auto& P=V.Pieces.AddDefaulted_GetRef();
            P.bDepot=U.depot;P.Id=U.id;P.Seat=uint8(U.seat);P.Kind=uint8(U.type);P.Group=uint8(G.selections[U.seat].Group);P.Home=int16(U.house);P.CardId=U.cardId;P.Health=int16(U.hp.DisplayHP());
            P.X=float(U.pos.X);P.Y=float(U.pos.Y);P.Yaw=int16(U.yaw);P.Carrier=int16(U.riderOf);
            P.Flags=uint8((U.flash?1:0)|(U.house>=0?2:0));
            if(U.flash){
                const auto* Endpoint=G.find(U.flashTarget);
                // An enemy repair may involve an unseen friendly of theirs. Never send that bearing.
                const bool Show=Endpoint&&Endpoint->active()&&
                    (ShilnaLan::Game::team(S)==ShilnaLan::Game::team(Endpoint->seat)||
                     (ShilnaLan::Game::team(S)==ShilnaLan::Game::team(U.seat)&&G.visible(S,*Endpoint)));
                const double Angle=Show?std::atan2(Endpoint->pos.Y-U.pos.Y,Endpoint->pos.X-U.pos.X):0.;
                P.MotionCue=FCUnitMotion::Encode(U.flashSerial,U.flashService,Show,Angle);
            }
            if(S==U.seat){
                P.Flags|=uint8((U.hold?4:0)|(U.disabled<<3));
                if(U.path.Count&&(U.recovery.Exhausted()||U.recovery.Waiting()||U.trafficWaiting))P.Flags|=128;
                if(U.path.Count){
                    auto D=U.path.Destination().Pos;
                    P.DestX=float(D.X);P.DestY=float(D.Y);P.Flags|=64;
                }
            }
        }
        if(!NewlySeen.IsEmpty())PC->ClientWreckBatch(G.round,NewlySeen);
    }
}
