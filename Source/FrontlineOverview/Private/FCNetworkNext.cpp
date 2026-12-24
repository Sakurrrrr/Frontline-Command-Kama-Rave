#include "FCNetworkNext.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FrontlineNetworkNext"
namespace {
const TCHAR* PortVillage=TEXT("/Game/Frontline/Maps/PortVillage");
const TCHAR* Hub=TEXT("/Game/Frontline/Maps/FullPort/FrontlineMainMenu");
const TCHAR* Sandbox=TEXT("/Game/Frontline/Maps/ArtSandbox");
const TCHAR* MatchMode=TEXT("/Script/FrontlineOverview.FCNetworkNextMode");
const TCHAR* EntryMode=TEXT("/Script/FrontlineOverview.FCNetworkNextEntryMode");

bool LoopbackFlag(){
 FString Bind;
 return FParse::Value(FCommandLine::Get(),TEXT("MULTIHOME="),Bind)&&Bind==TEXT("127.0.0.1");
}
bool LocalPC(const APlayerController* PC){return PC&&PC->IsLocalController()&&PC->GetWorld();}
bool PortNumber(const FString& Text,int32& Result){
 if(Text.Len()<4||Text.Len()>5)return false;
 for(TCHAR C:Text)if(C<'0'||C>'9')return false;
 Result=FCString::Atoi(*Text);return Result>=1024&&Result<=65535;
}
int32 HostPort(){
 FString Text;int32 Port=0;
 if(!FParse::Value(FCommandLine::Get(),TEXT("PORT="),Text))return 7777;
 return PortNumber(Text,Port)?Port:0;
}
FString SmokeRole(){
 FString S; FParse::Value(FCommandLine::Get(),TEXT("FCNetNextSmoke="),S);return S;
}
bool ObserveNormalLocal(){
 // Opt-in passive observations. Never add mock network traffic or run smoke actions.
 static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("FrontlineLocalObserve"))&&SmokeRole().IsEmpty();
 return Enabled;
}
void LogNormalView(const FFCLocalLobbyView& V,bool bHost,FString& Previous){
 const TCHAR* Phase=V.Phase==EFCLocalLobbyPhase::Lobby?TEXT("lobby"):
                    V.Phase==EFCLocalLobbyPhase::Match?TEXT("match"):TEXT("finished");
 // Log ready transitions, common five-second samples, and the terminal state.
 if(V.Phase==EFCLocalLobbyPhase::Match && V.MatchSeconds%5!=0)return;
 const FString Id=V.MatchId.IsValid()?V.MatchId.ToString(EGuidFormats::Digits):TEXT("pending");
 const TCHAR* Ending=V.Ending==EFCLocalLobbyEnd::GuestTimeout?TEXT("guest_timeout"):
   V.Ending!=EFCLocalLobbyEnd::MatchComplete?TEXT("none"):
   V.MatchFinish==EFCObjectiveFinish::TimeLimit?TEXT("time_limit"):
   V.MatchFinish==EFCObjectiveFinish::ScoreGoal?TEXT("score_goal"):TEXT("unknown");
 const TCHAR* Winner=V.Phase!=EFCLocalLobbyPhase::Finished?TEXT("none"):
   V.MatchWinner==EFCObjectiveSide::Amber?TEXT("amber"):
   V.MatchWinner==EFCObjectiveSide::Teal?TEXT("teal"):
   V.Ending==EFCLocalLobbyEnd::MatchComplete?TEXT("draw"):TEXT("none");
 // Compare only these public replicated fields; no addresses, connection IDs or resume credentials.
 const FString State=FString::Printf(TEXT("match=%s phase=%s remaining=%d amber=%d teal=%d host_ready=%d guest_ready=%d connected=%d ending=%s winner=%s"),
   *Id,Phase,V.MatchSeconds,V.AmberScore,V.TealScore,V.bHostReady?1:0,V.bGuestReady?1:0,
   V.bGuestConnected?1:0,Ending,Winner);
 if(State==Previous)return;
 Previous=State;
 UE_LOG(LogTemp,Display,TEXT("FRONTLINE_LOCAL_VIEW v=1 pid=%u role=%s map=PortVillage proto=%u %s state=%08X"),
   FPlatformProcess::GetCurrentProcessId(),bHost?TEXT("host"):TEXT("client"),fclobby::ProtocolVersion,*State,FCrc::StrCrc32(*State));
}
bool ReadProofRun(FGuid& Value){
 FString Text;
 return FParse::Value(FCommandLine::Get(),TEXT("FCNetNextRun="),Text)&&Text.Len()==32&&
        FGuid::ParseExact(Text,EGuidFormats::Digits,Value)&&Value.IsValid();
}
void LogSmokeProof(const TCHAR* Role,const TCHAR* Stage,const FFCLocalLobbyView& V){
 FGuid Run;
 if(!ReadProofRun(Run)||!V.MatchId.IsValid())return;
 const TCHAR* Phase=V.Phase==EFCLocalLobbyPhase::Finished?TEXT("finished"):
                    V.Phase==EFCLocalLobbyPhase::Match?TEXT("match"):TEXT("lobby");
 const TCHAR* Ending=V.Ending==EFCLocalLobbyEnd::GuestTimeout?TEXT("guest_timeout"):
                    V.Ending!=EFCLocalLobbyEnd::MatchComplete?TEXT("none"):
                    V.MatchFinish==EFCObjectiveFinish::TimeLimit?TEXT("complete"):TEXT("score_goal");
 const TCHAR* Winner=V.Phase!=EFCLocalLobbyPhase::Finished?TEXT("none"):
                    V.MatchWinner==EFCObjectiveSide::Amber?TEXT("amber"):
                    V.MatchWinner==EFCObjectiveSide::Teal?TEXT("teal"):TEXT("draw");
 // MatchId is server-created state; no connection address or resume token in this receipt.
 UE_LOG(LogTemp,Display,TEXT("FCNETPROOF v=2 run=%s role=%s stage=%s match=%s phase=%s ending=%s remaining=%d amber=%d teal=%d guest=%d reserved=%d winner=%s"),
   *Run.ToString(EGuidFormats::Digits),Role,Stage,*V.MatchId.ToString(EGuidFormats::Digits),Phase,Ending,
   V.MatchSeconds,V.AmberScore,V.TealScore,V.bGuestConnected?1:0,V.bGuestReserved?1:0,Winner);
}
bool SmokeProfileIsolated(const FString& Role){
 FString Expected;
 if(!FParse::Value(FCommandLine::Get(),TEXT("FCNetNextProfilePath="),Expected)||FPaths::IsRelative(Expected))return false;
 FPaths::NormalizeDirectoryName(Expected);
 const FString Tail=Role==TEXT("Host")?TEXT("HostUser"):TEXT("GuestUser");
 return FPaths::GetCleanFilename(Expected)==Tail&&FPaths::IsSamePath(FPaths::ProjectUserDir(),Expected);
}
bool CanAccessHost(const UWorld* W){
 if(!W||W->GetNetMode()!=NM_ListenServer||!LoopbackFlag()||HostPort()==0)return false;
 auto* Driver=W->GetNetDriver();
 if(!Driver)return false;
 const FString Actual=Driver->LowLevelGetNetworkNumber();
 return Actual==FString::Printf(TEXT("127.0.0.1:%d"),HostPort());
}

fclocalresult::Observation ResultObservation(const FFCLocalLobbyView& V,bool bHost){
 using namespace fclocalresult;
 Observation O;
 O.match={V.MatchId.A,V.MatchId.B,V.MatchId.C,V.MatchId.D};
 O.finished=V.Phase==EFCLocalLobbyPhase::Finished;
 O.seat=bHost?Seat::Amber:Seat::Teal;
 O.amber=V.AmberScore;O.teal=V.TealScore;O.secondsLeft=V.MatchSeconds;
 O.winner=V.MatchWinner==EFCObjectiveSide::Amber?Side::Amber:
          V.MatchWinner==EFCObjectiveSide::Teal?Side::Teal:Side::Neither;
 if(V.Ending==EFCLocalLobbyEnd::GuestTimeout&&V.MatchFinish==EFCObjectiveFinish::None)
  O.end=End::Disconnect;
 else if(V.Ending==EFCLocalLobbyEnd::MatchComplete)
  O.end=V.MatchFinish==EFCObjectiveFinish::TimeLimit?End::TimeLimit:
        V.MatchFinish==EFCObjectiveFinish::ScoreGoal?End::ScoreGoal:End::Unknown;
 return O;
}
FText FormatLocalResult(const fclocalresult::Receipt& R){
 using namespace fclocalresult;
 const FText SeatName=R.seat==Seat::Amber?LOCTEXT("LocalResultAmber","Янтарь"):LOCTEXT("LocalResultTeal","Бирюза");
 if(R.outcome==Outcome::Interrupted)
  return FText::Format(LOCTEXT("LocalResultInterrupted","Матч прерван: гость не вернулся · ты за {0}\nСчёт к моменту разрыва: Янтарь {1} : {2} Бирюза"),
                       SeatName,R.amber,R.teal);
 const FText OutcomeText=R.outcome==Outcome::Win?LOCTEXT("LocalResultWin","Победа"):
   R.outcome==Outcome::Loss?LOCTEXT("LocalResultLoss","Поражение"):LOCTEXT("LocalResultDraw","Ничья");
 const FText Reason=R.end==End::TimeLimit?LOCTEXT("LocalResultTime","Время вышло"):LOCTEXT("LocalResultGoal","Достигнут лимит очков");
 return FText::Format(LOCTEXT("LocalResultFinal","{0} · ты за {1}\n{2}. Янтарь {3} : {4} Бирюза"),
                      OutcomeText,SeatName,Reason,R.amber,R.teal);
}

class SFCNetMenu : public SCompoundWidget {
public:
 SLATE_BEGIN_ARGS(SFCNetMenu){}
   SLATE_ARGUMENT(APlayerController*,Owner)
 SLATE_END_ARGS()
 void Construct(const FArguments& A){
  Owner=A._Owner;
  const auto* Session=UFCNetworkNextSession::Find(Owner.Get());
  const FString InitialPort=FString::FromInt(Session?Session->PreferredPort():7777);
  ChildSlot[
   SNew(SVerticalBox)
   +SVerticalBox::Slot().AutoHeight().Padding(2,5)[SNew(STextBlock).Text(LOCTEXT("Title","Локальный матч 1 на 1 · только этот ПК"))]
   +SVerticalBox::Slot().AutoHeight()[
    SNew(SHorizontalBox)
    +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text(LOCTEXT("Host","Создать")).IsEnabled_Lambda([this](){return IsIdle();}).OnClicked_Lambda([this](){return Act(0);})]
    +SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SBox).WidthOverride(80)[SAssignNew(Port,SEditableTextBox).Text(FText::FromString(InitialPort)).HintText(LOCTEXT("Port","Порт"))]]
    +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text(LOCTEXT("Join","Войти")).IsEnabled_Lambda([this](){return IsIdle();}).OnClicked_Lambda([this](){return Act(1);})]
    +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text(LOCTEXT("Resume","Вернуться"))
     .IsEnabled_Lambda([this](){
       const auto* S=UFCNetworkNextSession::Find(Owner.Get());
       return IsIdle()&&S&&Port&&S->CanResume(Port->GetText().ToString());
     }).OnClicked_Lambda([this](){return Act(2);})]
   ]
   +SVerticalBox::Slot().AutoHeight().Padding(2,5)[SNew(STextBlock).Text_Lambda([this](){
    if(auto* S=UFCNetworkNextSession::Find(Owner.Get()))return S->LastNotice;
    return FText::GetEmpty();
   }).AutoWrapText(true)]
   +SVerticalBox::Slot().AutoHeight().Padding(2,5)[SNew(STextBlock).Text_Lambda([this](){
    if(auto* S=UFCNetworkNextSession::Find(Owner.Get()))return S->LastLocalResultText();
    return FText::GetEmpty();
   }).Visibility_Lambda([this](){
    const auto* S=UFCNetworkNextSession::Find(Owner.Get());
    return S&&S->HasLastLocalResult()?EVisibility::Visible:EVisibility::Collapsed;
   }).AutoWrapText(true)]
  ];
 }
private:
 TWeakObjectPtr<APlayerController> Owner;
 TSharedPtr<SEditableTextBox> Port;
 bool IsIdle() const {
  const auto* S=UFCNetworkNextSession::Find(Owner.Get());
  return S&&!S->IsTravelPending();
 }
 FReply Act(int32 Kind){
  auto* PC=Owner.Get();
  if(auto* S=UFCNetworkNextSession::Find(PC)){
   FText Result;
   const bool bRequested=Kind==0?S->Host(PC,Result):S->Join(PC,Port?Port->GetText().ToString():FString(),Kind==2,Result);
   S->LastNotice=bRequested?LOCTEXT("Working","Подключение…"):Result;
  }
  return FReply::Handled();
 }
};

class SFCNetOverlay : public SCompoundWidget {
public:
 SLATE_BEGIN_ARGS(SFCNetOverlay){}
   SLATE_ARGUMENT(AFCNetworkNextController*,Owner)
 SLATE_END_ARGS()
 void Construct(const FArguments& A){
  Owner=A._Owner;
  ChildSlot.HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(8,12)[
   SNew(SBox).WidthOverride(360)[
    SNew(SBorder).Padding(8).BorderBackgroundColor(FLinearColor(.025f,.032f,.037f,.9f))[
     SNew(SVerticalBox)
     +SVerticalBox::Slot().AutoHeight().Padding(2,4)[SNew(STextBlock).Text_Lambda([this](){return Caption();}).AutoWrapText(true)]
     +SVerticalBox::Slot().AutoHeight()[
      SNew(SHorizontalBox)
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text_Lambda([this](){
       const auto* V=View();
       return V&&(Owner.IsValid()&&Owner->IsListenHost()?V->bHostReady:V->bGuestReady)?LOCTEXT("Unready","Не готов"):LOCTEXT("Ready","Готов");
      }).IsEnabled_Lambda([this](){const auto* V=View();return V&&V->Phase==EFCLocalLobbyPhase::Lobby;})
        .OnClicked_Lambda([this](){if(Owner.IsValid())Owner->ClickReady();return FReply::Handled();})]
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text(LOCTEXT("Start","Старт"))
       .Visibility_Lambda([this](){return Owner.IsValid()&&Owner->IsListenHost()?EVisibility::Visible:EVisibility::Collapsed;})
       .IsEnabled_Lambda([this](){const auto* V=View();return V&&V->Phase==EFCLocalLobbyPhase::Lobby&&V->bHostReady&&V->bGuestReady&&V->bGuestConnected;})
       .OnClicked_Lambda([this](){if(Owner.IsValid())Owner->ClickStart();return FReply::Handled();})]
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SNew(SButton).Text(LOCTEXT("Leave","В штаб"))
       .OnClicked_Lambda([this](){if(Owner.IsValid()&&!Owner->ClickLeave())Notice=LOCTEXT("NoHQ","Штаб не найден.");return FReply::Handled();})]
     ]
     +SVerticalBox::Slot().AutoHeight()[
      SNew(SHorizontalBox).Visibility_Lambda([this](){const auto* V=View();return V&&V->Phase==EFCLocalLobbyPhase::Match?EVisibility::Visible:EVisibility::Collapsed;})
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SignalButton(0,LOCTEXT("Signal1","Точка 1"))]
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SignalButton(1,LOCTEXT("Signal2","Точка 2"))]
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SignalButton(2,LOCTEXT("Signal3","Точка 3"))]
      +SHorizontalBox::Slot().FillWidth(1).Padding(2)[SignalButton(INDEX_NONE,LOCTEXT("Clear","Отпустить"))]
     ]
     +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){return Notice;}).AutoWrapText(true)]
    ]
   ]
  ];
 }
private:
 TWeakObjectPtr<AFCNetworkNextController> Owner;
 FText Notice;
 const FFCLocalLobbyView* View()const{return Owner.IsValid()?Owner->ReadView():nullptr;}
 TSharedRef<SWidget> SignalButton(int32 I,const FText& Text){
  return SNew(SButton).Text(Text).OnClicked_Lambda([this,I](){
    if(Owner.IsValid())Owner->ServerChooseLocalSignal(I);return FReply::Handled();
  });
 }
 FText Caption()const {
  const auto* V=View();
  if(!V)return LOCTEXT("WaitState","Ожидаем состояние матча…");
  const FText Role=Owner.IsValid()&&Owner->IsListenHost()?LOCTEXT("Amber","Хост · янтарные"):LOCTEXT("Teal","Гость · бирюзовые");
  const FText Guest=V->bGuestConnected?LOCTEXT("Connected","гость подключён"):
   V->bGuestReserved?FText::Format(LOCTEXT("Grace","место сохранено: {0} с"),V->GraceSeconds):LOCTEXT("Waiting","ждём гостя");
  if(V->Phase==EFCLocalLobbyPhase::Lobby){
   const FText Status=V->bHostReady?LOCTEXT("Yes","да"):LOCTEXT("No","нет");
   const FText GuestReady=V->bGuestReady?LOCTEXT("Yes","да"):LOCTEXT("No","нет");
   return FText::Format(LOCTEXT("Setup","{0} · {1}\nГотовы: хост — {2}, гость — {3}"),Role,Guest,Status,GuestReady);
  }
  if(V->Phase==EFCLocalLobbyPhase::Finished){
   if(const auto R=fclocalresult::Summarize(ResultObservation(*V,Owner.IsValid()&&Owner->IsListenHost())))
    return FormatLocalResult(*R);
   return LOCTEXT("LocalResultMissing","Матч завершён. Ожидаем итог сервера…");
  }
  return FText::Format(LOCTEXT("Playing","{0} · {1}\nЯнтарные {2} — {3} Бирюзовые · {4} с"),Role,Guest,V->AmberScore,V->TealScore,V->MatchSeconds);
 }
};
} // namespace

TSharedRef<SWidget> MakeFrontlineLoopbackMenu(APlayerController* Controller){
 auto Panel=SNew(SFCNetMenu).Owner(Controller);
 if(ObserveNormalLocal()&&LocalPC(Controller)&&Controller->GetNetMode()==NM_Standalone&&
    Controller->GetWorld()->GetMapName()==FPackageName::GetShortName(FString(Hub)))
  if(auto* S=UFCNetworkNextSession::Find(Controller))S->ObserveRestoredHQ();
 return Panel;
}
void UFCNetworkNextSession::Initialize(FSubsystemCollectionBase& C){
 Super::Initialize(C);
 if(GEngine)FailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&UFCNetworkNextSession::OnFailure);
}
void UFCNetworkNextSession::Deinitialize(){
 if(GEngine&&FailureHandle.IsValid())GEngine->OnNetworkFailure().Remove(FailureHandle);
 Super::Deinitialize();
}
UFCNetworkNextSession* UFCNetworkNextSession::Find(const UObject* Context){
 auto* GI=Context?UGameplayStatics::GetGameInstance(Context):nullptr;
 return GI?GI->GetSubsystem<UFCNetworkNextSession>():nullptr;
}
int32 UFCNetworkNextSession::PreferredPort()const{
 const auto* GI=GetGameInstance();const auto* C=GI?GI->GetSubsystem<UFCLocalLobbyClient>():nullptr;
 if(C&&C->GetPreferredLoopbackPort()>=1024)return C->GetPreferredLoopbackPort();
 const int32 P=HostPort();return P>0?P:7777;
}
bool UFCNetworkNextSession::CanResume(const FString& PortText)const{
 const auto* GI=GetGameInstance();const auto* C=GI?GI->GetSubsystem<UFCLocalLobbyClient>():nullptr;
 int32 Port=0;
 return C&&PortNumber(PortText,Port)&&C->CanResumeOnLoopbackPort(Port);
}
bool UFCNetworkNextSession::IsTravelPending()const{return FPlatformTime::Seconds()<PendingUntil;}
void UFCNetworkNextSession::MarkConnected(){PendingUntil=0.0;LastNotice=FText::GetEmpty();}
void UFCNetworkNextSession::ObserveLocalResult(const FFCLocalLobbyView& View,bool bHost){
 LastResult.record(ResultObservation(View,bHost));
}
void UFCNetworkNextSession::ObserveRestoredHQ(){
 if(!ObserveNormalLocal())return;
 const auto* R=LastResult.latest();
 if(!R || R->outcome==fclocalresult::Outcome::Interrupted)return;
 const FGuid Id(R->match.a,R->match.b,R->match.c,R->match.d);
 if(!Id.IsValid()||Id==LastObservedHQ)return;
 LastObservedHQ=Id;
 UE_LOG(LogTemp,Display,TEXT("FRONTLINE_LOCAL_HQ v=1 pid=%u role=%s match=%s map=FrontlineMainMenu amber=%d teal=%d"),
   FPlatformProcess::GetCurrentProcessId(),R->seat==fclocalresult::Seat::Amber?TEXT("host"):TEXT("client"),
   *Id.ToString(EGuidFormats::Digits),R->amber,R->teal);
}
FText UFCNetworkNextSession::LastLocalResultText()const{
 if(const auto* R=LastResult.latest())
  return FText::Format(LOCTEXT("LocalResultPrevious","Последний локальный матч: {0}"),FormatLocalResult(*R));
 return FText::GetEmpty();
}
void UFCNetworkNextSession::OnFailure(UWorld* World,UNetDriver*,ENetworkFailure::Type,const FString&){
 if(World&&World->GetGameInstance()==GetGameInstance()){
  PendingUntil=0.0;
  // Do not surface raw net errors/travel URLs containing reconnection credentials.
  LastNotice=LOCTEXT("ConnectionError","Соединение прервано. Проверьте порт и попробуйте войти снова.");
  if(!SmokeRole().IsEmpty())UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_NETWORK_FAILURE"));
 }
}
bool UFCNetworkNextSession::Host(APlayerController* PC,FText& Error){
 if(IsTravelPending()){Error=LOCTEXT("TravelBusy","Подключение уже начинается.");return false;}
 if(!LocalPC(PC)||PC->GetWorld()->GetNetMode()!=NM_Standalone){Error=LOCTEXT("Already","Выйдите из текущего сеанса.");return false;}
 if(!LoopbackFlag()||HostPort()==0){Error=LOCTEXT("LocalFlag","Для хоста запустите игру с -MULTIHOME=127.0.0.1 -port=49743 (пример порта).");return false;}
 if(!FPackageName::DoesPackageExist(PortVillage)){Error=LOCTEXT("NoMap","Тестовая карта PortVillage не установлена.");return false;}
 const FString Options=FString::Printf(TEXT("listen?game=%s"),MatchMode);
 PendingUntil=FPlatformTime::Seconds()+15.0;
 UGameplayStatics::OpenLevel(PC,FName(PortVillage),true,Options);
 return true;
}
bool UFCNetworkNextSession::Join(APlayerController* PC,const FString& Text,bool bResume,FText& Error){
 if(IsTravelPending()){Error=LOCTEXT("TravelBusy","Подключение уже начинается.");return false;}
 int32 Port=0;
 if(!LocalPC(PC)||!PortNumber(Text,Port)){Error=LOCTEXT("BadPort","Введите локальный порт от 1024 до 65535.");return false;}
 auto* GI=GetGameInstance();auto* S=GI?GI->GetSubsystem<UFCLocalLobbyClient>():nullptr;
 if(!S||!S->JoinLoopbackLobby(Port,bResume)){
  Error=bResume?LOCTEXT("ResumeFailed","Нет места для возврата на этом порту. Сначала войдите в лобби."):
                LOCTEXT("JoinFailed","Не удалось начать подключение. Выйдите из текущего сеанса.");
  return false;
 }
 PendingUntil=FPlatformTime::Seconds()+15.0;
 return true;
}

AFCNetworkNextMode::AFCNetworkNextMode(){PlayerControllerClass=AFCNetworkNextController::StaticClass();}
void AFCNetworkNextMode::InitGame(const FString& MapName,const FString& Options,FString& Error){
 Super::InitGame(MapName,Options,Error);
 // Parent may pick the standalone UI controller for other maps. This mode is explicit.
 PlayerControllerClass=AFCNetworkNextController::StaticClass();
 auto* ObjectiveLoop=FindComponentByClass<UFCObjectiveLoopComponent>();
 if(ObjectiveLoop){
  ObjectiveLoop->ObjectiveCount=3;
  // Only test launches get short timing; normal matches retain configured intent.
  if(SmokeRole()==TEXT("Host")){ObjectiveLoop->CaptureSeconds=2;ObjectiveLoop->TimeLimit=40;ObjectiveLoop->ScoreGoal=100;}
 }
}
void AFCNetworkNextMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error){
 if(!IsAcceptedLoopbackWorld()){Error=TEXT("LOBBY_LOOPBACK_SOCKET_REQUIRED");return;}
 Super::PreLogin(Options,Address,Id,Error);
}
bool AFCNetworkNextMode::IsAcceptedLoopbackWorld()const{return HasAuthority()&&CanAccessHost(GetWorld());}
void AFCNetworkNextMode::AcceptSignal(AFCNetworkNextController* SignalController,int32 Point){
 if(!IsAcceptedLoopbackWorld()||!SignalController||SignalController->GetWorld()!=GetWorld()||Point<INDEX_NONE||Point>2)return;
 const auto* S=GetGameState<AFCLocalLobbyState>();
 if(!S||S->View.Phase!=EFCLocalLobbyPhase::Match)return;
 if(SignalController->IsListenHost())HostSignal=Point;
 else if(SignalController->GetNetConnection()&&S->View.bGuestConnected)GuestSignal=Point;
 else return;
 RefreshSignals();
}
void AFCNetworkNextMode::RefreshSignals(){
 for(int32 I=0;I<3;++I)SetLocalObjectivePresence(I,HostSignal==I,GuestSignal==I);
}
void AFCNetworkNextMode::Logout(AController* Exiting){
 const auto* C=Cast<AFCNetworkNextController>(Exiting);
 if(C&&C->IsLocalController())HostSignal=INDEX_NONE;
 Super::Logout(Exiting);
 const auto* S=GetGameState<AFCLocalLobbyState>();
 if(S&&!S->View.bGuestConnected)GuestSignal=INDEX_NONE;
 if(IsAcceptedLoopbackWorld())RefreshSignals();
}
AFCNetworkNextEntryMode::AFCNetworkNextEntryMode(){PlayerControllerClass=AFCNetworkNextController::StaticClass();}
void AFCNetworkNextController::BeginPlay(){
 Super::BeginPlay();
 if(!LocalPC(this))return;
 const ENetMode Mode=GetNetMode();
 if(Mode==NM_Client||Mode==NM_ListenServer)
  if(auto* Session=UFCNetworkNextSession::Find(this))Session->MarkConnected();
 const FString TestRole=SmokeRole();
 if(!TestRole.IsEmpty()){
  if((TestRole!=TEXT("Host")&&TestRole!=TEXT("Guest"))||!SmokeProfileIsolated(TestRole)){
   UE_LOG(LogTemp,Error,TEXT("FC_NETNEXT_PROFILE_REJECTED"));
   return;
  }
  FGuid Run;
  if(!ReadProofRun(Run)){
   UE_LOG(LogTemp,Error,TEXT("FC_NETNEXT_PROOF_RUN_REJECTED"));
   return;
  }
  UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_%s_PROFILE_ISOLATED"),TestRole==TEXT("Host")?TEXT("HOST"):TEXT("GUEST"));
 }
 if((Mode==NM_Client||Mode==NM_ListenServer)&&TestRole.IsEmpty()){
  BindResultSource();
  if(!ResultSource.IsValid())
   GetWorldTimerManager().SetTimer(ResultDiscoveryTimer,this,&AFCNetworkNextController::BindResultSource,.25f,true);
  if(auto* V=GetWorld()->GetGameViewport()){
   Overlay=SNew(SFCNetOverlay).Owner(this);
   V->AddViewportWidgetContent(Overlay.ToSharedRef(),90);
   FInputModeGameAndUI Input;Input.SetHideCursorDuringCapture(false);
   Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);SetInputMode(Input);bShowMouseCursor=true;
  }
 }
 if(!TestRole.IsEmpty())GetWorldTimerManager().SetTimer(SmokeTimer,this,&AFCNetworkNextController::RunSmoke,.25f,true);
}
void AFCNetworkNextController::EndPlay(EEndPlayReason::Type Why){
 if(GetWorld()){
  GetWorldTimerManager().ClearTimer(SmokeTimer);
  GetWorldTimerManager().ClearTimer(ResultDiscoveryTimer);
  if(Overlay)if(auto* V=GetWorld()->GetGameViewport())V->RemoveViewportWidgetContent(Overlay.ToSharedRef());
 }
 UnbindResultSource();Overlay.Reset();Super::EndPlay(Why);
}
void AFCNetworkNextController::BindResultSource(){
 if(!LocalPC(this)||(GetNetMode()!=NM_Client&&GetNetMode()!=NM_ListenServer))return;
 auto* GS=GetWorld()->GetGameState<AFCLocalLobbyState>();
 if(!GS)return;
 if(ResultSource.Get()!=GS){
  UnbindResultSource();
  ResultSource=GS;
  GS->OnViewChanged.AddUniqueDynamic(this,&AFCNetworkNextController::ReceiveLocalResult);
 }
 GetWorldTimerManager().ClearTimer(ResultDiscoveryTimer);
 ReceiveLocalResult(GS->View); // Handles an already-replicated result.
}
void AFCNetworkNextController::UnbindResultSource(){
 if(auto* GS=ResultSource.Get())
  GS->OnViewChanged.RemoveDynamic(this,&AFCNetworkNextController::ReceiveLocalResult);
 ResultSource.Reset();
}
void AFCNetworkNextController::ReceiveLocalResult(const FFCLocalLobbyView& View){
 if(!LocalPC(this)||!SmokeRole().IsEmpty()||(GetNetMode()!=NM_Client&&GetNetMode()!=NM_ListenServer))return;
 if(ObserveNormalLocal()&&GetWorld()->GetMapName()==FPackageName::GetShortName(FString(PortVillage)))
  LogNormalView(View,IsListenHost(),PreviousObservedState);
 if(auto* Session=UFCNetworkNextSession::Find(this))Session->ObserveLocalResult(View,IsListenHost());
}
bool AFCNetworkNextController::IsListenHost()const{return IsLocalController()&&GetNetMode()==NM_ListenServer;}
const FFCLocalLobbyView* AFCNetworkNextController::ReadView()const{
 const auto* W=GetWorld();const auto* S=W?W->GetGameState<AFCLocalLobbyState>():nullptr;
 return S?&S->View:nullptr;
}
void AFCNetworkNextController::ClickReady(){
 if(const auto* V=ReadView())if(V->Phase==EFCLocalLobbyPhase::Lobby)ServerSetLocalReady(!(IsListenHost()?V->bHostReady:V->bGuestReady));
}
void AFCNetworkNextController::ClickStart(){if(IsListenHost())ServerStartLocalMatch();}
bool AFCNetworkNextController::ClickLeave(){
 if(!LocalPC(this)||!FPackageName::DoesPackageExist(Hub))return false;
 if(const auto* View=ReadView())ReceiveLocalResult(*View); // Capture a just-finished match before travel.
 UGameplayStatics::OpenLevel(this,FName(Hub),true);return true;
}
void AFCNetworkNextController::ServerChooseLocalSignal_Implementation(int32 Point){
 if(auto* W=GetWorld())if(auto* Mode=W->GetAuthGameMode<AFCNetworkNextMode>())Mode->AcceptSignal(this,Point);
}
void AFCNetworkNextController::RunSmoke(){
 const FString TestRole=SmokeRole();
 const ENetMode Mode=GetNetMode();
 auto* S=UFCNetworkNextSession::Find(this);
 if(TestRole==TEXT("Host") && IsListenHost() && CanAccessHost(GetWorld())){
  const auto* V=ReadView();if(!V)return;
  if(!bHostEntered){bHostEntered=true;UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_ENTER"));}
  if(V->Phase==EFCLocalLobbyPhase::Lobby){
   if(!bSentReady){bSentReady=true;ServerSetLocalReady(true);}
   if(V->bGuestConnected&&!bSentSignal){
     bSentSignal=true;UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_GUEST_JOINED"));
   }
   if(V->bGuestReady&&V->bHostReady&&!bSentStart){
    bSentStart=true;UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_BOTH_READY"));ServerStartLocalMatch();
   }
   return;
  }
  if(V->Phase==EFCLocalLobbyPhase::Match){
   if(!bHostSawMatch){
    bHostSawMatch=true;LogSmokeProof(TEXT("host"),TEXT("start"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_MATCH"));ServerChooseLocalSignal(0);
   }
   if(!V->bGuestConnected&&V->bGuestReserved&&!bHostSawDrop){
    bHostSawDrop=true;LogSmokeProof(TEXT("host"),TEXT("drop"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_DROP"));
   }
   if(bHostSawDrop&&V->bGuestConnected&&!bHostSawRejoin){
    bHostSawRejoin=true;LogSmokeProof(TEXT("host"),TEXT("rejoin"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_REJOIN"));
   }
  }else if(!bLoggedFinish&&bHostSawRejoin&&V->Ending==EFCLocalLobbyEnd::MatchComplete&&V->AmberScore>0&&V->TealScore>0){
   bLoggedFinish=true;LogSmokeProof(TEXT("host"),TEXT("finish"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_HOST_FINISHED"));
  }
  return;
 }
 if(TestRole!=TEXT("Guest")||!S)return;
 if(Mode==NM_Standalone && GetWorld()->GetTimeSeconds()>=1.5){
  FString Port;FParse::Value(FCommandLine::Get(),TEXT("FCNetNextPort="),Port);
  FText Error;
  if(!S->bGuestInitialRequested){
   S->bGuestInitialRequested=true;
   UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_JOIN_REQUEST"));
   if(!S->Join(this,Port,false,Error))UE_LOG(LogTemp,Error,TEXT("FC_NETNEXT_GUEST_JOIN_FAILED"));
  }else if(S->bGuestSawScore&&!S->bGuestResumeRequested){
   S->bGuestResumeRequested=true;
   UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_REJOIN_REQUEST"));
   if(!S->Join(this,Port,true,Error))UE_LOG(LogTemp,Error,TEXT("FC_NETNEXT_GUEST_REJOIN_FAILED"));
  }
  return;
 }
 if(Mode!=NM_Client)return;
 const auto* V=ReadView();if(!V||!V->bGuestConnected)return;
 if(V->Phase==EFCLocalLobbyPhase::Lobby&&!bSentReady){
  bSentReady=true;UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_READY_SENT"));ServerSetLocalReady(true);
 }
 if(V->Phase==EFCLocalLobbyPhase::Match){
  if(!bSentSignal){bSentSignal=true;ServerChooseLocalSignal(1);}
  if(V->AmberScore>0&&V->TealScore>0&&!S->bGuestSawScore){
   S->bGuestSawScore=true;LogSmokeProof(TEXT("guest"),TEXT("before_leave"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_MATCH_STATE"));
   if(FPackageName::DoesPackageExist(Sandbox)){
    const FString Options=FString::Printf(TEXT("game=%s"),EntryMode);
    UGameplayStatics::OpenLevel(this,FName(Sandbox),true,Options);
   }
  }else if(S->bGuestResumeRequested&&!S->bGuestResumeObserved&&V->AmberScore>0&&V->TealScore>0){
   S->bGuestResumeObserved=true;LogSmokeProof(TEXT("guest"),TEXT("after_resume"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_REJOIN_STATE"));
  }
 }else if(V->Phase==EFCLocalLobbyPhase::Finished&&S->bGuestResumeObserved&&!bLoggedFinish&&
          V->Ending==EFCLocalLobbyEnd::MatchComplete&&V->AmberScore>0&&V->TealScore>0){
  bLoggedFinish=true;LogSmokeProof(TEXT("guest"),TEXT("finish"),*V);UE_LOG(LogTemp,Display,TEXT("FC_NETNEXT_GUEST_FINISHED"));
 }
}
#undef LOCTEXT_NAMESPACE

