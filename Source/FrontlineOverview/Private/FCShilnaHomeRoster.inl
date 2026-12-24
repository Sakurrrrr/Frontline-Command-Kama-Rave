// Local single-player board housing only. No gameplay stats or terrain/house transforms change.
#include "FCShilnaHome.h"
#include "FCShilnaHomeZoneDraw.h"
#include "FCShilnaGarrisonLabelLayout.h"
#include "FCShilnaHomeZonePickAudit.inl"
#include "FCShilnaHomeEntry.h"
#include "FCShilnaWater.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
namespace {
namespace HomeLabels=FCShilnaGarrisonLabelLayout;
using FCHomeRect=FCOverviewMap::Rect;
using FCHomeRects=TArray<FCHomeRect,TInlineAllocator<24>>;
struct FCHomeBadge {
 int32 Group=INDEX_NONE,Occupied=0,Incoming=0,Anchor=INDEX_NONE,Card=INDEX_NONE;
 bool SelectedHere=false,Mixed=false,Hovered=false,Placed=false;
 FVector2D Projected=FVector2D::ZeroVector;FCHomeRect Box{};
 int Priority() const {return HomeLabels::Priority(Occupied,Incoming);}
};
using FCHomeBadges=TArray<FCHomeBadge,TInlineAllocator<24>>;
const TCHAR* FCHomeText(const TCHAR* Ru,const TCHAR* En){
 // Use normal board localization; English is an explicit launch option.
 static const bool English=[](){FString V;return (FParse::Value(FCommandLine::Get(),TEXT("culture="),V)||FParse::Value(FCommandLine::Get(),TEXT("language="),V))&&V.StartsWith(TEXT("en"),ESearchCase::IgnoreCase);}();
 return English?En:Ru;
}
bool FCIsHomeRider(const AFCFullPortUnit* U){
 if(!IsValid(U)||U->GetSide()!=EFCFullPortSide::Player)return false;
 const int32 C=U->GetBoardCardId();return C>=0&&(C<48||FCExpanded::Known(C))&&(C%24)/3==1;
}
void FCHomeBoardObstructions(APlayerController* PC,int32 W,int32 H,FCHomeRects& Out){
 const auto Mini=FCOverviewMap::Layout(W,H,FCOverviewMap::Compact);Out.Add(Mini);
 Out.Add(FCOverviewMap::CameraButton(Mini,true));Out.Add(FCOverviewMap::CameraButton(Mini,false));
 if(W>=1055)Out.Add({W-356.,12.,343.,70.});
 const auto* Pawn=Cast<AFCOverviewPawn>(PC->GetPawn());
 const double Panel=FMath::Max(0.,FMath::Min(695.,W-24.)),PanelHeight=Pawn&&!Pawn->GetInspection().IsEmpty()?143.:117.;
 Out.Add({12.,12.,Panel,PanelHeight});
 if(Pawn&&Pawn->IsHelpVisible()&&H>230){
  const double HelpHeight=W>=620&&H>=400?153.:105.;
  Out.Add({12.,H-HelpHeight-12.,Panel,HelpHeight});
 }
}
bool FCHomeProjectZone(APlayerController* PC,int32 Group,FVector2D& Out){
 const auto Homes=FCShilnaHome::Members(Group);if(Homes.IsEmpty())return false;
 FVector Q=FVector::ZeroVector;double Top=-1.e30;
 for(int32 I:Homes){const FVector Roof=FCShilnaHome::Roof(I);Q+=Roof;Top=FMath::Max(Top,Roof.Z);}
 Q/=double(Homes.Num());Q.Z=Top+2.;
 return PC->ProjectWorldLocationToScreen(Q,Out,false);
}
void FCHomeGatherBadges(APlayerController* PC,int32 W,int32 H,const TMap<int32,int32>& Occupied,
 const TMap<int32,int32>& Pending,const TSet<int32>& Selected,int32 Hover,FCHomeBadges& Out){
 if(!PC||(Occupied.IsEmpty()&&Pending.IsEmpty()&&Hover==INDEX_NONE))return;
 TMap<int32,FCHomeBadge> ByGroup;
 const auto Add=[&](int32 House)->FCHomeBadge&{
  const int32 Group=FCShilnaHome::At(House).Group;auto& B=ByGroup.FindOrAdd(Group);
  B.Group=Group;return B;
 };
 for(const auto& P:Occupied){auto& B=Add(P.Value);++B.Occupied;B.SelectedHere|=Selected.Contains(P.Key);
  if(B.Anchor==INDEX_NONE||P.Value<B.Anchor)B.Anchor=P.Value;}
 for(const auto& P:Pending){auto& B=Add(P.Value);++B.Incoming;
  if(!B.Occupied&&(B.Anchor==INDEX_NONE||P.Value<B.Anchor))B.Anchor=P.Value;}
 if(Hover!=INDEX_NONE)Add(Hover).Hovered=true;
 for(const auto& P:ByGroup)Out.Add(P.Value);
 // Hover-only cards may never displace a visible, clickable occupied or pending card.
 Out.Sort([](const FCHomeBadge& A,const FCHomeBadge& B){
  return A.Priority()!=B.Priority()?A.Priority()>B.Priority():A.Group<B.Group;
 });
 FCHomeRects Used;FCHomeBoardObstructions(PC,W,H,Used);
 // Objective labels render over this HUD layer. Pre-reserve their fixed display lanes
 // in both the HUD and the click path without requiring an active HUD canvas.
 if(W>=620&&H>=400)if(const auto* Game=PC->GetWorld()?PC->GetWorld()->GetAuthGameMode<AFCOverviewGameMode>():nullptr;Game&&Game->UsesShilnaAuthoredObjectiveAreas())
  for(int32 I=0;I<Game->GetExpectedFullPortObjectiveCount();++I){
   FVector C;float Radius=0.f;FVector2D Pt;
   if(Game->GetSoloMapMarkerGeometry(I,C,Radius)&&PC->ProjectWorldLocationToScreen({C.X,C.Y,C.Z+36.},Pt,false))
    if(const auto R=FCSoloLabelLayout::MarkerCaption(W,H,Pt.X,Pt.Y,168.,16.))Used.Add(*R);
  }
 for(auto& B:Out){
  if(!FCHomeProjectZone(PC,B.Group,B.Projected))continue;
  const auto R=HomeLabels::Place(W,H,{B.Projected.X,B.Projected.Y},
       std::span<const FCHomeRect>(Used.GetData(),Used.Num()));
  if(R){B.Box=*R;B.Placed=true;Used.Add(*R);}
 }
}
[[maybe_unused]] bool FCHomeProjectedEmptyBadge(APlayerController* PC,int32 House,FCHomeRect& Out){
 if(House==INDEX_NONE||!PC)return false;
 FCHomeBadges Badges;int32 W=0,H=0;PC->GetViewportSize(W,H);
 FCHomeGatherBadges(PC,W,H,{},{},{},House,Badges);
 if(Badges.IsEmpty()||!Badges[0].Placed)return false;
 Out=Badges[0].Box;return true;
}
int32 FCHomePickGroupBadge(APlayerController* PC,FVector2D Cursor,const TMap<int32,int32>& Occupied,
 const TMap<int32,int32>& Pending,const TSet<int32>& Selected,bool bAllowPending){
 if(!PC||(Occupied.IsEmpty()&&(!bAllowPending||Pending.IsEmpty())))return INDEX_NONE;
 int32 W=0,H=0;PC->GetViewportSize(W,H);
 FCHomeBadges Badges;FCHomeGatherBadges(PC,W,H,Occupied,Pending,Selected,INDEX_NONE,Badges);
 for(const auto& B:Badges)if(B.Placed&&(bAllowPending||B.Occupied>0)&&HomeLabels::Hit(B.Box,{Cursor.X,Cursor.Y}))return B.Anchor;
 return INDEX_NONE;
}
[[maybe_unused]] bool FCHomeFindRealBadge(APlayerController* PC,int32 Group,const TMap<int32,int32>& Occupied,const TMap<int32,int32>& Pending,
 const TSet<int32>& Selected,FCHomeRect& Out){
 if(!PC)return false;
 int32 W=0,H=0;PC->GetViewportSize(W,H);
 FCHomeBadges Badges;FCHomeGatherBadges(PC,W,H,Occupied,Pending,Selected,INDEX_NONE,Badges);
 for(const auto& B:Badges)if(B.Group==Group&&B.Placed&&B.Occupied>0){Out=B.Box;return true;}
 return false;
}
void FCHomeBadgeCaptions(const TArray<TObjectPtr<AFCFullPortUnit>>& Units,const TMap<int32,int32>& Occupied,FCHomeBadges& Badges){
 if(Occupied.IsEmpty())return;
 // Only actual indoor units contribute the title, not a pending room assignment.
 for(const AFCFullPortUnit* U:Units){
  if(!IsValid(U))continue;
  const auto* House=Occupied.Find(U->GetUnitId());if(!House)continue;
  const int32 Card=U->GetBoardCardId(),Group=FCShilnaHome::At(*House).Group;
  for(auto& B:Badges)if(B.Group==Group){
   if(B.Card==INDEX_NONE)B.Card=Card;else if(B.Card!=Card)B.Mixed=true;
   break;
  }
 }
}
void FCHomeDrawBadge(AHUD* HUD,const FCHomeBadge& B,const FLinearColor& Ink,const AFCOverviewGameMode* Game){
 if(!B.Placed)return;
 const auto& R=B.Box;const double Bottom=R.y+R.h;
 // One garrison card is attached to one parcel. Leave the entire world within its colored contour unfilled.
 const FLinearColor Rim(Ink.R,Ink.G,Ink.B,.84f);
 HUD->DrawLine(B.Projected.X,B.Projected.Y,FMath::Clamp(B.Projected.X,R.x+8.,R.x+R.w-8.),Bottom,
  FLinearColor(Ink.R,Ink.G,Ink.B,.64f),1.15f);
 HUD->DrawRect(FLinearColor(.035f,.043f,.044f,.95f),R.x,R.y,R.w,R.h);
 HUD->DrawRect(FLinearColor(Ink.R*.18f,Ink.G*.18f,Ink.B*.18f,.76f),R.x+2.,R.y+1.,R.w-4.,R.h-2.);
 HUD->DrawRect(Ink,R.x,R.y,2.4f,R.h);
 HUD->DrawLine(R.x,R.y,R.x+R.w,R.y,Rim,B.SelectedHere?2.1f:1.15f);
 HUD->DrawLine(R.x+R.w,R.y,R.x+R.w,Bottom,Rim,1.f);
 HUD->DrawLine(R.x,Bottom,R.x+R.w,Bottom,Rim,1.f);
 // Game UI infantry symbol; it is decorative and does not create another hit target.
 const double X=R.x+7.,Y=R.y+9.,X1=X+19.,Y1=Y+13.;
 for(const auto& L:{FVector4(X,Y,X1,Y),FVector4(X1,Y,X1,Y1),FVector4(X1,Y1,X,Y1),FVector4(X,Y1,X,Y),
      FVector4(X,Y,X1,Y1),FVector4(X1,Y,X,Y1)})HUD->DrawLine(L.X,L.Y,L.Z,L.W,Rim,1.f);
 FString Title=Game&&B.Card!=INDEX_NONE&&!B.Mixed?Game->GetSoloShopCardLabel(B.Card):
     FString(FCHomeText(TEXT("Гарнизон"),TEXT("Garrison")));
 if(Title.IsEmpty()||Title[0]==TEXT('#'))Title=FCHomeText(TEXT("Гарнизон"),TEXT("Garrison"));
 if(Title.Len()>32)Title=Title.Left(32);
 constexpr float MainScale=.91f,StatusScale=.74f;
 float TW=0.,TH=0.;HUD->GetTextSize(Title,TW,TH,nullptr,MainScale);
 if(TW>R.w-40.){
  FString Short;
  do{Title=Title.LeftChop(1);Short=Title+TEXT("\u2026");HUD->GetTextSize(Short,TW,TH,nullptr,MainScale);}
  while(TW>R.w-40.&&Title.Len()>1);
  Title=MoveTemp(Short);
 }
 const int32 Capacity=FCShilnaHome::Members(B.Group).Num();
 const FString Status=B.Incoming>0?FString::Printf(TEXT("%d/%d  +%d %s"),B.Occupied,Capacity,B.Incoming,FCHomeText(TEXT("идут"),TEXT("inbound"))):
     FString::Printf(TEXT("%s %d/%d"),FCHomeText(TEXT("Занято"),TEXT("Inside")),B.Occupied,Capacity);
 HUD->DrawText(Title,FLinearColor(.98f,.97f,.92f,1.f),R.x+32.,R.y+3.,nullptr,MainScale);
 HUD->DrawText(Status,Ink,R.x+32.,R.y+19.,nullptr,StatusScale);
}
}
int32 UFCFullPortRosterComponent::PickHome(APlayerController* PC,FVector2D Cursor,bool bOccupiedLabels) const {
 if(!bShilnaHomesActive||!PC)return INDEX_NONE;
 if(bOccupiedLabels&&!bOrdersInputSuppressed){
  const int32 Badge=FCHomePickGroupBadge(PC,Cursor,HomeOccupied,HomePending,Selected,true);if(Badge!=INDEX_NONE)return Badge;
 }
 FVector O,D;if(!PC->DeprojectScreenPositionToWorld(Cursor.X,Cursor.Y,O,D))return INDEX_NONE;
 // Preserve direct roof/facade hits (including at oblique camera angles), unless actual terrain occludes them.
 const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
 if(!Game||D.Z>=-1.e-6)return INDEX_NONE;
 double HitDist=0.;const int32 House=FCShilnaHome::Pick(O,D,&HitDist);
 FVector Ground;
 if(House!=INDEX_NONE){
  if(HitDist<=1.||!Game->TraceShilnaTerrain(O,O+D*(HitDist-.8),Ground))return House;
 }else if(!Game->TraceShilnaTerrain(O,O+D*140000.,Ground))return INDEX_NONE;
 // Only a real visible ground hit can select the bounded courtyard; an infinite plane or
 // the broad phase bounds would let empty land act as a garrison.
 return FCShilnaHomeZone::Lookup({Ground.X,Ground.Y});
}
int32 UFCFullPortRosterComponent::PickOccupiedHomeBadge(APlayerController* PC,FVector2D Cursor) const {
 if(!bShilnaHomesActive||bOrdersInputSuppressed)return INDEX_NONE;
 return FCHomePickGroupBadge(PC,Cursor,HomeOccupied,HomePending,Selected,false);
}
void UFCFullPortRosterComponent::HomeNotice(const FString& S){
 HomeMessage=S;HomeMessageUntil=GetWorld()->GetTimeSeconds()+3.;
}
bool UFCFullPortRosterComponent::OrderHome(int32 House){
 if(!bShilnaHomesActive||House==INDEX_NONE||!CanAcceptLocalOrders())return false;
 if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&!Game->AllowsSoloBoardOrders())return false;
 const auto Chosen=GetSelectedUnits();TArray<AFCFullPortUnit*> Riders;
 for(auto* U:Chosen)if(FCIsHomeRider(U)&&!U->IsHidden())Riders.Add(U);
 if(Riders.IsEmpty())return false;
 const int32 G=FCShilnaHome::At(House).Group;const auto Members=FCShilnaHome::Members(G);
 TMap<int32,int32> Used;for(const auto& P:HomeOccupied)Used.Add(P.Value,P.Key);
 for(const auto& P:HomePending)Used.Add(P.Value,P.Key);
 int32 Assigned=0;
 for(auto* U:Riders){const int32 Id=U->GetUnitId();const auto Pos=U->GetActorLocation();const FVector2D From(Pos.X,Pos.Y);
  FVector2D Door=FVector2D::ZeroVector;
  const auto Available=[&](int32 I){const int32* Owner=Used.Find(I);return !Owner||*Owner==Id;};
  const auto Dist2=[&](int32 I){const auto& F=FCShilnaHome::At(I);return FVector2D::DistSquared(From,{F.X,F.Y});};
  // A full/blocked first house must not swallow a click on an otherwise available local block.
  const int32 H=FCShilnaHomeEntry::SelectRoom(House,Members,Available,Dist2,[&](int32 I){
   const auto& F=FCShilnaHome::At(I);const FVector2D Preferred=FCShilnaHome::Door(I,From);
   const auto Reach=[&](FVector2D Candidate){
    if(!FCShilnaWater::OnDryLand({Candidate.X,Candidate.Y})||
       !U->IssueMove(Candidate,FCFullPortOrder::Pace::Move,false,MoveArea))return false;
    Door=Candidate;return true;
   };
   if(Reach(Preferred))return true;
   return FCShilnaHomeEntry::VisitFacadeDoors(F.HX,F.HY,[&](double A,double B){
    const FVector2D Candidate(F.X+A*F.C-B*F.S,F.Y+A*F.S+B*F.C);
    return FVector2D::DistSquared(Candidate,Preferred)>.0001 && Reach(Candidate);
   });
  });
  if(H==INDEX_NONE)continue;
  SoloSeats.Cancel(0,static_cast<unsigned>(Id));
  // The water router does not overwrite on rejection. Commit reservation and door only
  // after its route succeeded, then free the unit's previous room, not another squad's.
  if(const int32* Old=HomePending.Find(Id);Old&&*Old!=H)Used.Remove(*Old);
  HomeDoors.Add(Id,Door);HomePending.Add(Id,H);Used.Add(H,Id);++Assigned;
 }
 HomeNotice(Assigned?FString::Printf(TEXT("%s %d / %d"),FCHomeText(TEXT("В квартал:"),TEXT("Entering block:")),Assigned,Riders.Num()):FString(FCHomeText(TEXT("В этом квартале нет свободных мест или прохода"),TEXT("No free or reachable home in this block"))));
 UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME order group=%d houses=%d accepted=%d riders=%d"),G,Members.Num(),Assigned,Riders.Num());
 return true;
}
void UFCFullPortRosterComponent::AdvanceHomes(){
 if(!bShilnaHomesActive||bPaused)return;
 if(HomePending.IsEmpty()&&HomeOccupied.IsEmpty())return;
 TMap<int32,AFCFullPortUnit*> Live;for(AFCFullPortUnit* U:Units)if(IsValid(U))Live.Add(U->GetUnitId(),U);
 for(auto I=HomeOccupied.CreateIterator();I;++I)if(!Live.Contains(I.Key())){HomeDoors.Remove(I.Key());I.RemoveCurrent();}
 for(auto I=HomePending.CreateIterator();I;++I){
  auto* U=Live.FindRef(I.Key());const auto* Goal=HomeDoors.Find(I.Key());
  if(!U||!Goal||U->IsHidden()||U->IsMovementBlocked()){HomeDoors.Remove(I.Key());I.RemoveCurrent();continue;}
  auto P=U->GetActorLocation();
  if(FVector2D::DistSquared({P.X,P.Y},*Goal)>4.){
   if(!U->HasMoveOrder()){HomeDoors.Remove(I.Key());I.RemoveCurrent();}continue;
  }
  if(!FCShilnaWater::OnDryLand({P.X,P.Y})){HomeDoors.Remove(I.Key());I.RemoveCurrent();continue;}
  const int32 Id=I.Key(),House=I.Value();U->Halt();U->SetActorEnableCollision(false);U->SetActorHiddenInGame(true);U->SetSelected(false);U->SetActorTickEnabled(false);
  HomeOccupied.Add(Id,House);I.RemoveCurrent();
  HomeNotice(FCHomeText(TEXT("Пехота в квартале. U: выйти"),TEXT("Infantry inside. U: leave")));UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME entered unit=%d group=%d node=%d"),Id,FCShilnaHome::At(House).Group,FCShilnaHome::At(House).Node);
 }
}
bool UFCFullPortRosterComponent::LeaveSelectedHomes(){
 if(!bShilnaHomesActive||HomeOccupied.IsEmpty()||!CanAcceptLocalOrders())return false;
 if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&!Game->AllowsSoloBoardOrders())return false;
 bool HadSelected=false;int32 Count=0,Busy=0;for(AFCFullPortUnit* U:Units){if(!IsValid(U)||!Selected.Contains(U->GetUnitId()))continue;
  const int32 Id=U->GetUnitId();if(!HomeOccupied.Contains(Id))continue;HadSelected=true;
  const auto P=U->GetActorLocation();bool Clear=FCShilnaWater::OnDryLand({P.X,P.Y});
  for(const AFCFullPortUnit* Other:Units){if(!IsValid(Other)||Other==U||Other->IsHidden())continue;if(FVector::DistSquared2D(P,Other->GetActorLocation())<12.*12.){Clear=false;break;}}
  if(!Clear){++Busy;continue;}HomeOccupied.Remove(Id);
  HomeDoors.Remove(Id);U->Halt();U->RefreshShilnaPresentation();U->SetActorEnableCollision(true);U->SetActorHiddenInGame(false);U->SetSelected(true);
  ++Count;UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME exited unit=%d"),Id);
 }
 if(Busy)HomeNotice(FCHomeText(TEXT("Вход занят. Освободите его и снова нажмите U"),TEXT("Entrance blocked. Clear it and press U again.")));
 else if(Count)HomeNotice(FString::Printf(TEXT("%s %d"),FCHomeText(TEXT("Из квартала вышли:"),TEXT("Squads outside:")),Count));return HadSelected;
}
bool UFCFullPortRosterComponent::SelectOccupiedHome(APlayerController* PC,FVector2D Cursor,bool bBadgeOnly){
 if(!bShilnaHomesActive||HomeOccupied.IsEmpty())return false;
 const int32 H=bBadgeOnly?PickOccupiedHomeBadge(PC,Cursor):PickHome(PC,Cursor,false);if(H==INDEX_NONE)return false;
 const int32 G=FCShilnaHome::At(H).Group;bool Found=false;
 for(const auto& It:HomeOccupied)if(FCShilnaHome::At(It.Value).Group==G){Selected.Add(It.Key);Found=true;}
 if(Found)HomeNotice(FCHomeText(TEXT("Гарнизон выбран. U: выйти; ПКМ по земле: выйти и идти"),TEXT("Garrison selected. U: leave; right-click ground: leave and move")));return Found;
}
void UFCFullPortRosterComponent::AppendHousingPlateReservations(APlayerController* PC,int32 W,int32 H,
 TFunctionRef<void(double,double,double,double)> Add) const {
 if(!bShilnaHomesActive||!PC)return;
 if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&Game->IsSoloDeploymentPhase())return;
 FCHomeBadges Badges;
 FCHomeGatherBadges(PC,W,H,HomeOccupied,HomePending,Selected,HomeHover,Badges);
 for(const auto& B:Badges)if(B.Placed)Add(B.Box.x,B.Box.y,B.Box.w,B.Box.h);
}
void UFCFullPortRosterComponent::DrawHousing(AHUD* HUD,APlayerController* PC,int32 W,int32 H) const {
 if(!bShilnaHomesActive||!HUD||!PC||!GetWorld())return;
 const double Now=GetWorld()->GetTimeSeconds();
 if(bOrdersInputSuppressed)HomeHover=INDEX_NONE;
 else if(Now>=HomeHoverAt){
  HomeHover=INDEX_NONE;float X=0,Y=0;
  if(PC->GetMousePosition(X,Y)&&X>=0.f&&Y>=0.f&&X<W&&Y<H){
   FCHomeRects Blockers;FCHomeBoardObstructions(PC,W,H,Blockers);
   if(!Blockers.ContainsByPredicate([&](FCHomeRect R){return HomeLabels::Hit(R,{X,Y});}))HomeHover=PickHome(PC,{X,Y},true);
  }
  HomeHoverAt=Now+.14;
 }
 FCHomeBadges Badges;FCHomeGatherBadges(PC,W,H,HomeOccupied,HomePending,Selected,HomeHover,Badges);
 FCHomeBadgeCaptions(Units,HomeOccupied,Badges);
 bool Amber=false,Teal=false;FFCFullPortSkirmishAI::ResolvePresence(this,true,false,Amber,Teal);
 const FLinearColor Faction=Amber?FLinearColor(1.f,.48f,.28f,.99f):FLinearColor(.24f,.93f,.81f,.99f);
 const FLinearColor Available(.97f,.84f,.57f,.97f);
 auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
 const auto Ink=[&](const FCHomeBadge& B){
  if(B.Priority()==0)return Available;
  FLinearColor C=Faction;if(B.Occupied==0)C.A=.74f;
  return C;
 };
 // Paint shared ground boundaries first, then cards. One contour per active parcel;
 // no world floor, no simultaneous outline for each home, no overlay on every untouched house.
 for(const auto& B:Badges)
  FCShilnaHomeZoneDraw::Draw(HUD,PC,Game,B.Group,W,H,Ink(B),B.Hovered||B.SelectedHere?2.45f:1.75f);
 for(const auto& B:Badges)FCHomeDrawBadge(HUD,B,Ink(B),Game);
 const bool Msg=Now<HomeMessageUntil;
 if((Msg||HomeHover!=INDEX_NONE)&&!bOrdersInputSuppressed&&W>460&&H>180){
  const FString S=Msg?HomeMessage:FString(FCHomeText(TEXT("Пехота: ПКМ по крыше или внутри контура; U — выйти"),
    TEXT("Infantry: right-click a roof or yard to enter; press U to leave")));
  float TW=0,TH=0;HUD->GetTextSize(S,TW,TH,nullptr,.88f);float X=FMath::Max(4.f,(W-TW)*.5f);
  HUD->DrawRect(FLinearColor(.02f,.06f,.06f,.86f),X-4,H-48,TW+8,TH+5);HUD->DrawText(S,Available,X,H-47,nullptr,.88f);
 }
}

#if !UE_BUILD_SHIPPING
void UFCFullPortRosterComponent::AdvanceHomeAudit(){
 if(!bShilnaHomesActive||HomeAuditStep==3||!CanAcceptLocalOrders())return;
 static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaHomeAudit"));if(!Enabled)return;
 static FVector Origin=FVector::ZeroVector;
 auto* PC=GetWorld()->GetFirstPlayerController();if(!PC)return;
 if(HomeAuditStep==0){
  int32 W=0,H=0;PC->GetViewportSize(W,H);if(W<32||H<32)return;
  HomeAuditStart=GetWorld()->GetTimeSeconds();HomeAuditStep=1;
 }
 if(HomeAuditStep==1){
  if(GetWorld()->GetTimeSeconds()<HomeAuditStart+.6)return;
  if(FParse::Param(FCommandLine::Get(),TEXT("FCShilnaHomeZonePickAudit"))&&
     !FCCheckHomeZonePick(Cast<AFCOverviewGameMode>(GetOwner()),PC,[&](FVector2D Pt){return PickHome(PC,Pt,false);})){
   HomeAuditStep=3;FPlatformMisc::RequestExitWithStatus(false,34);return;
  }
  // Resolve a real, visible roof by camera projection and the exact click hit-test, not a mock house.
  double Best=1.e30;int32 Which=INDEX_NONE; int32 W=0,H=0;PC->GetViewportSize(W,H);
  for(int32 I=0;I<FCShilnaHome::Count();++I){FVector2D Pt;auto Roof=FCShilnaHome::Roof(I);
   if(!PC->ProjectWorldLocationToScreen(Roof,Pt,false)||Pt.X<W*.18||Pt.X>W*.82||Pt.Y<H*.18||Pt.Y>H*.80)continue;
   const double D=FVector2D::DistSquared(Pt,{W*.5,H*.55});if(D>=Best||PickHome(PC,Pt,false)!=I)continue;
   const auto& F=FCShilnaHome::At(I);const FVector2D C(F.X,F.Y);const auto Door=FCShilnaHome::Door(I,C+FVector2D(72.,0.));const auto From=Door+(Door-C).GetSafeNormal()*10.;
   if(!FCShilnaWater::OnDryLand({From.X,From.Y})||!FCShilnaWater::ClearSegment({From.X,From.Y},{Door.X,Door.Y}))continue;
   bool Clear=true;for(const AFCFullPortUnit* V:Units){if(IsValid(V)&&!V->IsHidden()&&FVector::DistSquared2D(FVector(Door.X,Door.Y,0.),V->GetActorLocation())<28.*28.){Clear=false;break;}}
   if(!Clear)continue;
   FCOverviewMap::Rect BadgeBox{};
   if(!FCHomeProjectedEmptyBadge(PC,I,BadgeBox))continue;
   const FVector2D Badge(BadgeBox.x+BadgeBox.w*.5,BadgeBox.y+BadgeBox.h*.5);
   for(const AFCFullPortUnit* V:Units){FVector2D Q;if(IsValid(V)&&V->GetSide()==EFCFullPortSide::Player&&ProjectUnit(PC,V,Q)&&FVector2D::DistSquared(Q,Badge)<34.*34.){Clear=false;break;}}
   if(!Clear)continue;
   Which=I;Best=D;
  }
  if(Which==INDEX_NONE){if(GetWorld()->GetTimeSeconds()>HomeAuditStart+8.){UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HOME_AUDIT FAIL no projected house"));HomeAuditStep=3;FPlatformMisc::RequestExitWithStatus(false,33);}return;}
  const auto& F=FCShilnaHome::At(Which);const FVector2D C(F.X,F.Y);const auto Door=FCShilnaHome::Door(Which,C+FVector2D(72.,0.));const auto From=Door+(Door-C).GetSafeNormal()*10.;
  auto* U=SpawnToken(EFCFullPortSide::Player,EFCFullPortRole::Guard,From);
  if(!U){UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HOME_AUDIT FAIL fixture spawn"));HomeAuditStep=3;FPlatformMisc::RequestExitWithStatus(false,33);return;}
  U->BindBoardCard(3);U->ApplyRustUnitAppearance(0,3);HomeAuditUnit=U;HomeAuditHouse=Which;Origin=U->GetActorLocation();
  HomeAuditPrevSelected=Selected;Selected.Reset();
  bool Rejected=false;
  for(AFCFullPortUnit* V:Units){if(!IsValid(V)||V->GetSide()!=EFCFullPortSide::Player||FCIsHomeRider(V))continue;
    Selected.Add(V->GetUnitId());Rejected=!OrderHome(Which);break;}
  Selected.Reset();Selected.Add(U->GetUnitId());RefreshSelection();FVector2D Pt;
  const bool Projected=PC->ProjectWorldLocationToScreen(FCShilnaHome::Roof(Which),Pt,false)&&PickHome(PC,Pt,false)==Which;
  const bool Ordered=Projected&&OrderHome(Which)&&HomePending.Contains(U->GetUnitId());
  HomeAuditChecks=Rejected&&Ordered&&!U->IsHidden();HomeAuditStep=2;
  UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME_AUDIT fixture id=%d cluster=%d houses=%d projected=%d ordered=%d vehicle_rejected=%d"),U->GetUnitId(),F.Group,FCShilnaHome::Members(F.Group).Num(),Projected,Ordered,Rejected);return;
 }
 if(HomeAuditStep==2){
  auto* U=HomeAuditUnit.Get();if(!U){UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HOME_AUDIT FAIL lost fixture"));HomeAuditStep=3;FPlatformMisc::RequestExitWithStatus(false,33);return;}
  const int32 Id=U->GetUnitId();if(!HomeOccupied.Contains(Id)&&GetWorld()->GetTimeSeconds()<HomeAuditStart+8.)return;
  const bool Inside=HomeOccupied.Contains(Id)&&U->IsHidden()&&!U->GetActorEnableCollision()&&!U->HasMoveOrder()&&IsSeatedFigure(U);
  const FVector AtDoor=U->GetActorLocation();const auto& F=FCShilnaHome::At(HomeAuditHouse);const auto Members=FCShilnaHome::Members(F.Group);
  const int32 AtDoorPresence=CountSideInRadius(EFCFullPortSide::Player,AtDoor,3.f), AtDoorCredit=CountControlTokensInRadius(EFCFullPortSide::Player,AtDoor,3.f);
  Selected.Reset();FCOverviewMap::Rect BadgeBox{};
  bool Click=false;if(FCHomeFindRealBadge(PC,F.Group,HomeOccupied,HomePending,Selected,BadgeBox)){
   const FVector2D Pt(BadgeBox.x+BadgeBox.w*.5,BadgeBox.y+BadgeBox.h*.5);
   BeginViewportSelection(Pt);EndViewportSelection(PC,Pt,true,false);
   Click=Selected.Contains(Id)&&GetSelectedCount()==0;
  }
  // An ordinary visible unit at the entrance must hold the squad inside, without losing its selection.
  auto* Obstacle=SpawnToken(EFCFullPortSide::Player,EFCFullPortRole::Scout,FVector2D(AtDoor.X,AtDoor.Y));
  const bool Held=Obstacle&&LeaveSelectedHomes()&&HomeOccupied.Contains(Id)&&U->IsHidden()&&Selected.Contains(Id);
  if(Obstacle){Obstacle->Destroy();Units.Remove(Obstacle);}
  LeaveSelectedHomes();const bool Left=!HomeOccupied.Contains(Id)&&!U->IsHidden()&&U->GetActorEnableCollision()&&FVector::DistSquared(AtDoor,U->GetActorLocation())<.01;
  const bool Presence=AtDoorPresence==1&&CountSideInRadius(EFCFullPortSide::Player,AtDoor,3.f)==1&&AtDoorCredit==0&&CountControlTokensInRadius(EFCFullPortSide::Player,AtDoor,3.f)==0;
  HomePending.Remove(Id);HomeOccupied.Remove(Id);HomeDoors.Remove(Id);U->Destroy();Units.Remove(U);Selected=HomeAuditPrevSelected;RefreshSelection();HomeAuditStep=3;
  const double Travel=FVector::Dist2D(Origin,AtDoor);const bool Walked=Travel>=6.&&FCShilnaWater::OnDryLand({AtDoor.X,AtDoor.Y});
  const bool Ok=HomeAuditChecks&&Inside&&Click&&Left&&Held&&Presence&&Walked;
  UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME_AUDIT_WALK unit=%d cm=%.2f"),Id,Travel);
  if(Ok){UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME_AUDIT PASS houses=%d groups=%d group_size=%d projected=1 entered=1 badge_selected=1 blocked_exit_held=1 exit_no_teleport=1 vehicle_rejected=1 presence_once=1 new_capture_credit=0"),FCShilnaHome::Count(),FCShilnaHome::Groups(),Members.Num());}
  else {UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HOME_AUDIT FAIL checks=%d inside=%d clicked=%d held=%d exit=%d presence=%d"),HomeAuditChecks,Inside,Click,Held,Left,Presence);}
  FPlatformMisc::RequestExitWithStatus(false,Ok?0:32);
 }
}
#endif
