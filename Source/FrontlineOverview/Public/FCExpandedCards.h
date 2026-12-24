#pragma once
namespace FCExpanded {
inline constexpr int First=358, PerArmy=30, Total=First+7*PerArmy, Capacity=113;
inline constexpr int Locals[]={72,73,74,96,75,76,77,99,100,78,79,80,102,81,82,83,105,84,85,87,88,89,111,112,90,91,92,93,94,95};
inline constexpr int Sources[]={0,1,2,24,3,4,5,27,28,6,7,8,30,9,10,11,33,12,13,15,16,17,39,40,18,19,20,21,22,23};
inline constexpr int ByLocal[]={0,1,2,4,5,6,9,10,11,13,14,15,17,18,-1,19,20,21,24,25,26,27,28,29,3,-1,-1,7,8,-1,12,-1,-1,16,-1,-1,-1,-1,-1,22,23};
constexpr int Index(int L){return L>=72&&L<Capacity?ByLocal[L-72]:-1;}
constexpr bool Known(int L){return Index(L)>=0;}
constexpr bool Added(int I){return I>=First&&I<Total;}
constexpr int Group(int I){return Added(I)?(I-First)/PerArmy:-1;}
constexpr int Local(int I){return Added(I)?Locals[(I-First)%PerArmy]:-1;}
constexpr int Global(int G,int L){return G>=0&&G<7&&Known(L)?First+G*PerArmy+Index(L):-1;}
constexpr int Art(int L){return Known(L)?Sources[Index(L)]:L;}
// Full stable identity contract. Existing Rust-derived IDs are never re-numbered.
inline constexpr int Groups=7, LegacyArmyCards=51, ArmyCards=LegacyArmyCards+PerArmy;
inline constexpr int HQGlobal=336,HQLocal=48,LegacyExtraFirst=337;
constexpr bool LegacyDeckLocal(int L){return (L>=0&&L<48)||L==49||L==60||L==63;}
constexpr bool DeckLocal(int L){return LegacyDeckLocal(L)||Known(L);}
constexpr int Stable(int G,int L){
    if(G<0||G>=Groups||L<0)return -1;
    if(Known(L))return Global(G,L);
    if(L<48)return G*48+L;
    if(L==HQLocal)return HQGlobal;
    if(L==49)return LegacyExtraFirst+3*G;
    if(L==60)return LegacyExtraFirst+3*G+1;
    if(L==63)return LegacyExtraFirst+3*G+2;
    return -1;
}
constexpr int ExpectedLocal(int I){
    if(I<0||I>=Total)return -1;
    if(Added(I))return Local(I);
    if(I<HQGlobal)return I%48;
    if(I==HQGlobal)return HQLocal;
    const int Extras[]={49,60,63};
    return Extras[(I-LegacyExtraFirst)%3];
}
constexpr int ExpectedGroup(int I){
    if(I<0||I>=Total||I==HQGlobal)return -1;
    if(Added(I))return Group(I);
    return I<HQGlobal?I/48:(I-LegacyExtraFirst)/3;
}
constexpr bool Complete(){
    if(sizeof(Locals)/sizeof(int)!=PerArmy||sizeof(Sources)/sizeof(int)!=PerArmy||
       sizeof(ByLocal)/sizeof(int)!=Capacity-72||Capacity>256)return false;
    bool Seen[Total]{};
    for(int K=0;K<PerArmy;++K){
        const int L=Locals[K],S=Sources[K];
        // Preserve the actual donor's category and activation point slot.
        if(L<72||L>=Capacity||LegacyDeckLocal(L)||Index(L)!=K||!LegacyDeckLocal(S)||
           S>=48||L%24/3!=S%24/3||L%3!=S%3)return false;
    }
    for(int L=72;L<Capacity;++L){
        const int K=Index(L);
        if(K<-1||K>=PerArmy||(K>=0&&Locals[K]!=L))return false;
    }
    for(int G=0;G<Groups;++G){
        int Count=0;
        for(int L=0;L<Capacity;++L){
            const int I=Stable(G,L);
            if(L==HQLocal){if(I!=HQGlobal)return false;continue;}
            if(!DeckLocal(L)){if(I!=-1)return false;continue;}
            if(I<0||I>=Total||Seen[I]||ExpectedGroup(I)!=G||ExpectedLocal(I)!=L)return false;
            Seen[I]=true;++Count;
        }
        if(Count!=ArmyCards)return false;
    }
    for(int I=0;I<Total;++I)if(I!=HQGlobal&&!Seen[I])return false;
    return true;
}
static_assert(Complete());
static_assert(Total==568 && ArmyCards==81 && HQGlobal==336);
static_assert(sizeof(ByLocal)/sizeof(int)==Capacity-72 && sizeof(Locals)/sizeof(int)==PerArmy);
static_assert(!Known(64)&&!Known(98)&&!Known(Capacity)&&Global(6,Local(567))==567);
}
