#pragma once

// Key binding policy is independent of Slate and contains no gameplay actions.
namespace FCMenuShortcuts
{
    enum class Tab { Start, Profiles, Settings, Catalog };
    enum class Key { Other, Tab, F, One, Two, Three, Four };
    enum class Action { None, Consume, FocusTab, FocusSearch };
    struct Chord
    {
        Key KeyCode=Key::Other;
        bool Ctrl=false, Shift=false, Alt=false, Command=false, Repeat=false;
    };
    struct Plan { Action Act=Action::None; Tab Target=Tab::Start; };
    inline constexpr int TabCount=4;
    inline constexpr int N(Tab T){return static_cast<int>(T);}
    inline constexpr bool Valid(Tab T){return N(T)>=0&&N(T)<TabCount;}
    inline constexpr Tab Cycle(Tab Current,int Delta)
    {
        return Valid(Current)?static_cast<Tab>((N(Current)+TabCount+Delta)%TabCount):Tab::Start;
    }

    inline constexpr Plan Resolve(Chord K,Tab Current)
    {
        if(!K.Ctrl||K.Alt||K.Command||!Valid(Current))return {};
        Plan Out;
        if(K.KeyCode==Key::Tab)
            Out={Action::FocusTab,Cycle(Current,K.Shift?-1:1)};
        else if(K.Shift)
            return {}; // No Ctrl+Shift+F/number shell or IME conflicts.
        else if(K.KeyCode==Key::F)
            Out={Action::FocusSearch,Current==Tab::Profiles?Tab::Profiles:Tab::Catalog};
        else if(K.KeyCode>=Key::One&&K.KeyCode<=Key::Four)
            Out={Action::FocusTab,static_cast<Tab>(static_cast<int>(K.KeyCode)-static_cast<int>(Key::One))};
        if(K.Repeat&&Out.Act!=Action::None)Out.Act=Action::Consume;
        return Out;
    }
}
