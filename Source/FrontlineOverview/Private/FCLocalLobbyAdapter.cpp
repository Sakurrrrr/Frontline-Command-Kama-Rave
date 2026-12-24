#include "FCLocalLobbyAdapter.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"

namespace {
bool BoundToLoopback() {
 FString Bind;
 return FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),Bind) && Bind==TEXT("127.0.0.1");
}
bool LocalPeer(const FString& A) {
 if(A==TEXT("127.0.0.1"))return true;
 const FString Prefix=TEXT("127.0.0.1:");
 if(!A.StartsWith(Prefix)||A.Len()<=Prefix.Len()||A.Len()>Prefix.Len()+5)return false;
 const FString Port=A.Mid(Prefix.Len());
 for(TCHAR C:Port)if(C<'0'||C>'9')return false;
 const int32 P=FCString::Atoi(*Port);return P>0&&P<=65535;
}
struct FJoinOptions { fclobby::U32 Version=0; FGuid Previous; bool bValid=false; };
FJoinOptions ParseJoin(const FString& Options) {
 FJoinOptions R;
 if(UGameplayStatics::ParseOption(Options,TEXT("FCProto"))!=TEXT("1"))return R;
 R.Version=fclobby::ProtocolVersion;
 const FString Text=UGameplayStatics::ParseOption(Options,TEXT("FCResume"));
 if(!Text.IsEmpty() && (Text.Len()!=32 || !FGuid::ParseExact(Text,EGuidFormats::Digits,R.Previous) || !R.Previous.IsValid()))return R;
 R.bValid=true;return R;
}
fclobby::Token CoreToken(const FGuid& G){
 return {(fclobby::U64(G.A)<<32)|G.B,(fclobby::U64(G.C)<<32)|G.D};
}
FString JoinError(fclobby::Result R){
 switch(R){
  case fclobby::Result::Ok:return {};
  case fclobby::Result::BadVersion:return TEXT("LOBBY_VERSION");
  case fclobby::Result::Conflict:return TEXT("LOBBY_FULL");
  case fclobby::Result::BadToken:return TEXT("LOBBY_RESUME_NOT_AVAILABLE");
  default:return TEXT("LOBBY_NOT_AVAILABLE");
 }
}
}
void AFCLocalLobbyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(AFCLocalLobbyState,View);
}
void AFCLocalLobbyState::UpdateFromServer(const FFCLocalLobbyView& NewView){
 if(!HasAuthority())return;View=NewView;OnRep_View();ForceNetUpdate();
}
void AFCLocalLobbyState::OnRep_View(){OnViewChanged.Broadcast(View);}

bool UFCLocalLobbyClient::HostLoopbackLobby(FName Level){
 UGameInstance* GI=GetGameInstance();UWorld* W=GI?GI->GetWorld():nullptr;
 if(!W||W->GetNetMode()!=NM_Standalone||!BoundToLoopback()||Level.IsNone())return false;
 // No arbitrary travel options from callers; the map must opt into this GameMode.
 const FString Name=Level.ToString();
 if(!Name.StartsWith(TEXT("/Game/")))return false;
 for(TCHAR C:Name)
    if(!((C>='0'&&C<='9')||(C>='A'&&C<='Z')||(C>='a'&&C<='z')||C=='_'||C=='/'))return false;
 UGameplayStatics::OpenLevel(W,Level,true,TEXT("listen"));return true;
}
bool UFCLocalLobbyClient::JoinLoopbackLobby(int32 Port,bool bResume){
 UGameInstance* GI=GetGameInstance();UWorld* W=GI?GI->GetWorld():nullptr;
 if(!W||W->GetNetMode()!=NM_Standalone||Port<1024||Port>65535)return false;
 APlayerController* PC=GI?GI->GetFirstLocalPlayerController():nullptr;
 if(!PC)return false;
 if(bResume && !CanResumeOnLoopbackPort(Port)) return false;
 FString URL=FString::Printf(TEXT("127.0.0.1:%d?FCProto=1"),Port);
 if(bResume)URL+=TEXT("?FCResume=")+Credential.ToString(EGuidFormats::Digits);
 else Credential.Invalidate();
 LastPort=Port;
 PC->ClientTravel(URL,TRAVEL_Absolute);
 return true;
}
void UFCLocalLobbyClient::ReceiveCredential(FGuid Value){if(LastPort>0&&Value.IsValid())Credential=Value;}

void AFCLocalLobbyController::ServerSetLocalReady_Implementation(bool bReady){
 if(auto* Mode=GetWorld()->GetAuthGameMode<AFCLocalLobbyMode>())Mode->SetReadyFrom(this,bReady);
}
void AFCLocalLobbyController::ServerStartLocalMatch_Implementation(){
 if(auto* Mode=GetWorld()->GetAuthGameMode<AFCLocalLobbyMode>())Mode->StartFrom(this);
}
void AFCLocalLobbyController::ClientReceiveLocalCredential_Implementation(FGuid Credential){
 if(UGameInstance* GI=GetGameInstance()) {
  if(auto* Store=GI->GetSubsystem<UFCLocalLobbyClient>())Store->ReceiveCredential(Credential);
 }
}

AFCLocalLobbyMode::AFCLocalLobbyMode(){
 GameStateClass=AFCLocalLobbyState::StaticClass();
 PlayerControllerClass=AFCLocalLobbyController::StaticClass();
 if(auto* Objective=FindComponentByClass<UFCObjectiveLoopComponent>())Objective->bAutoStart=false;
}
void AFCLocalLobbyMode::BeginPlay(){
 if(auto* Objective=FindComponentByClass<UFCObjectiveLoopComponent>()){
  Objective->OnClockChanged.AddDynamic(this,&AFCLocalLobbyMode::OnMatchClock);
  Objective->OnMatchFinished.AddDynamic(this,&AFCLocalLobbyMode::OnObjectiveLoopEnd);
 }
 Super::BeginPlay();
 GetWorldTimerManager().SetTimer(GraceTimer,this,&AFCLocalLobbyMode::AdvanceGrace,1.f,true);
 Publish();
}
void AFCLocalLobbyMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error){
 if(GetNetMode()!=NM_ListenServer||!BoundToLoopback()||!LocalPeer(Address)) {Error=TEXT("LOBBY_LOOPBACK_ONLY");return;}
 const FJoinOptions J=ParseJoin(Options);
 if(!J.bValid){Error=TEXT("LOBBY_INVALID_OPTIONS");return;}
 Error=JoinError(Lobby.canJoin(J.Version,CoreToken(J.Previous)));
 if(Error.IsEmpty())Super::PreLogin(Options,Address,Id,Error);
}
APlayerController* AFCLocalLobbyMode::Login(UPlayer* NewPlayer,ENetRole RequestedRole,const FString& Portal,const FString& Options,const FUniqueNetIdRepl& Id,FString& Error){
 // UWorld assigns the controller's UPlayer after Login; inspect the actual
 // engine-owned UPlayer here, not GetNetConnection on the new controller.
 const bool bLocal=Cast<ULocalPlayer>(NewPlayer)!=nullptr;
 const bool bRemote=Cast<UNetConnection>(NewPlayer)!=nullptr;
 FJoinOptions J;
 if(bLocal){
  if(bHostAssigned){Error=TEXT("LOBBY_HOST_ALREADY_ASSIGNED");return nullptr;}
 } else {
  if(!bRemote||GetNetMode()!=NM_ListenServer||!BoundToLoopback()){Error=TEXT("LOBBY_LOOPBACK_ONLY");return nullptr;}
  J=ParseJoin(Options);
  if(!J.bValid){Error=TEXT("LOBBY_INVALID_OPTIONS");return nullptr;}
  Error=JoinError(Lobby.canJoin(J.Version,CoreToken(J.Previous)));
  if(!Error.IsEmpty())return nullptr;
 }
 APlayerController* PC=Super::Login(NewPlayer,RequestedRole,Portal,Options,Id,Error);
 if(!PC)return nullptr;
 const TWeakObjectPtr<APlayerController> Key(PC);
 if(bLocal){bHostAssigned=true;Leases.Add(Key,Lobby.host());return PC;}
 const FGuid Next=FGuid::NewGuid();
 const auto Decision=Lobby.join(J.Version,CoreToken(Next),CoreToken(J.Previous));
 if(Decision.result!=fclobby::Result::Ok){Error=JoinError(Decision.result);PC->Destroy();return nullptr;}
 Leases.Add(Key,Decision.lease);
 PendingCredentials.Add(Key,Next);
 return PC;
}
void AFCLocalLobbyMode::PostLogin(APlayerController* PC){
 Super::PostLogin(PC);
 const TWeakObjectPtr<APlayerController> Key(PC);
 FGuid Credential;
 if(PendingCredentials.RemoveAndCopyValue(Key,Credential)){
  if(auto* LC=Cast<AFCLocalLobbyController>(PC))LC->ClientReceiveLocalCredential(Credential);
 }
 Publish();
}
void AFCLocalLobbyMode::Logout(AController* A){
 if(APlayerController* PC=Cast<APlayerController>(A)){
  const TWeakObjectPtr<APlayerController> Key(PC);fclobby::Lease Lease;
  PendingCredentials.Remove(Key);
  if(Leases.RemoveAndCopyValue(Key,Lease)){
   if(Lease.slot==fclobby::Slot::Guest)Lobby.disconnected(Lease);
   else if(Lobby.view().phase==fclobby::Phase::Lobby){Lobby.ready(Lease,false);bHostAssigned=false;}
  }
 }
 Super::Logout(A);Publish();
}
void AFCLocalLobbyMode::SetReadyFrom(AFCLocalLobbyController* PC,bool bReady){
 if(const auto* Lease=Leases.Find(TWeakObjectPtr<APlayerController>(PC))){
  const auto V=Lobby.view().revision;
  if(Lobby.ready(*Lease,bReady)==fclobby::Result::Ok && Lobby.view().revision!=V)Publish();
 }
}
void AFCLocalLobbyMode::StartFrom(AFCLocalLobbyController* PC){
 const auto* Lease=Leases.Find(TWeakObjectPtr<APlayerController>(PC));
 auto* Objective=FindComponentByClass<UFCObjectiveLoopComponent>();
 if(!Lease||Lobby.canStart(*Lease)!=fclobby::Result::Ok||!Objective)return;
 // The component settings are validated by StartMatch. A bad config cannot start the lobby.
 if(!Objective->StartMatch())return;
 if(Lobby.start(*Lease)!=fclobby::Result::Ok){Objective->ResetMatch();return;}
 LastMatch.MatchId=FGuid::NewGuid();
 LastMatch.MatchWinner=EFCObjectiveSide::None;LastMatch.MatchFinish=EFCObjectiveFinish::None;
 Publish();
}
bool AFCLocalLobbyMode::SetLocalObjectivePresence(int32 Point,bool bAmber,bool bTeal){
 if(!HasAuthority()||Lobby.view().phase!=fclobby::Phase::Match)return false;
 auto* Objective=FindComponentByClass<UFCObjectiveLoopComponent>();
 return Objective&&Objective->SetObjectivePresence(Point,bAmber,bTeal);
}
void AFCLocalLobbyMode::AdvanceGrace(){
 const auto Before=Lobby.view();Lobby.advance(1);
 const auto After=Lobby.view();
 if(Before.revision==After.revision)return;
 if(After.end==fclobby::End::GuestTimeout){
  if(auto* Objective=FindComponentByClass<UFCObjectiveLoopComponent>())Objective->ResetMatch();
 }
 Publish();
}
void AFCLocalLobbyMode::OnMatchClock(int32 Elapsed,int32 Remaining,int32 AmberScore,int32 TealScore){
 (void)Elapsed;
 LastMatch.MatchSeconds=Remaining;LastMatch.AmberScore=AmberScore;LastMatch.TealScore=TealScore;
 if(Lobby.view().phase==fclobby::Phase::Match)Publish();
}
void AFCLocalLobbyMode::OnObjectiveLoopEnd(EFCObjectiveSide Winner,EFCObjectiveFinish Reason){
 if(Lobby.finish(Lobby.host())!=fclobby::Result::Ok)return;
 LastMatch.MatchWinner=Winner;
 LastMatch.MatchFinish=Reason;
 Publish();
}
void AFCLocalLobbyMode::Publish(){
 if(auto* GS=GetGameState<AFCLocalLobbyState>()){
  const auto V=Lobby.view();auto Out=LastMatch;
  Out.Phase=V.phase==fclobby::Phase::Match?EFCLocalLobbyPhase::Match:
      V.phase==fclobby::Phase::Finished?EFCLocalLobbyPhase::Finished:EFCLocalLobbyPhase::Lobby;
  Out.Ending=V.end==fclobby::End::MatchComplete?EFCLocalLobbyEnd::MatchComplete:
      V.end==fclobby::End::GuestTimeout?EFCLocalLobbyEnd::GuestTimeout:EFCLocalLobbyEnd::None;
  Out.bHostReady=V.hostReady;Out.bGuestConnected=V.guestConnected;Out.bGuestReady=V.guestReady;
  Out.bGuestReserved=V.guestReserved;Out.GraceSeconds=static_cast<int32>(V.graceRemaining);
  GS->UpdateFromServer(Out);
 }
}

