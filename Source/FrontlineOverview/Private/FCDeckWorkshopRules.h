#pragma once
#include "FCMenuModel.h"
#include "FCCombatCatalog.h"

namespace FCDeckWorkshopRules {
enum class AddState { Ready, Locked, Headquarters, WrongGroup, Already, Full, OverBudget };
inline constexpr int GlobalId(int Group,int Local){return FCCombatCatalog::StableCardId(Group,Local);}
inline AddState CanAdd(const FCMenu::Editor& E,int Group,int Local,bool Editable)
{
    if(!Editable||GlobalId(Group,Local)<0)return AddState::Locked;
    if(Local==FCCombatCatalog::HQSlot)return AddState::Headquarters;
    if(Group!=E.Group)return AddState::WrongGroup;
    const auto& D=E.Draft;
    if(std::find(D.begin(),D.end(),Local)!=D.end())return AddState::Already;
    if(D.size()>=40)return AddState::Full;
    if(FCMenu::GetDeckPoints(D)+FCMenu::CardPoints(Local)>FCMenu::DeckPointLimit)return AddState::OverBudget;
    return AddState::Ready;
}
}
