#pragma once
#include <array>
#include <cmath>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace FCSettings
{
    // Unreal FrameRateLimit 0 means uncapped. Selectable presets plus valid custom caps.
    inline constexpr std::array<float,8> FpsPresets={30.f,60.f,90.f,120.f,144.f,165.f,240.f,0.f};
    inline bool ValidCap(float F)
    {
        return std::isfinite(F)&&(F==0.f||(F>=10.f&&F<=500.f));
    }
    inline float SafeCap(float Observed){return ValidCap(Observed)?Observed:0.f;}
    inline float NextCap(float Observed)
    {
        if(!ValidCap(Observed)||Observed==0.f)return FpsPresets.front();
        for(const float P:FpsPresets)if(P>Observed)return P;
        return 0.f;
    }
    inline bool EstablishedProfile(std::string_view Id)
    {
        if(Id.size()!=32)return false;
        bool bNonZero=false;
        for(char C:Id)
        {
            if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')||(C>='A'&&C<='F')))return false;
            bNonZero|=C!='0';
        }
        return bNonZero;
    }
    inline bool DeckId(std::string_view S)
    {
        return S.size()==5&&S[0]=='g'&&S[1]>='1'&&S[1]<='7'&&S[2]=='-'&&S[3]=='s'&&S[4]>='1'&&S[4]<='3';
    }
    struct Snapshot
    {
        int Quality=-1;  // Engine -1: custom/mixed scalability.
        float Fps=0.f;
        int WindowMode=0;  // Menu's model: 0 windowed, 1 borderless, 2 fullscreen.
        std::string Deck,ProfileId;
    };
    inline bool Valid(const Snapshot& V)
    {
        return (V.Quality>=-1&&V.Quality<=4)&&ValidCap(V.Fps)&&V.WindowMode>=0&&V.WindowMode<=2&&DeckId(V.Deck)&&EstablishedProfile(V.ProfileId);
    }
    inline std::string StableFps(float F)
    {
        std::ostringstream S;
        S.imbue(std::locale::classic());
        S<<std::setprecision(9)<<(F==0.f?0.f:F);
        return S.str();
    }
    inline std::optional<std::string> ObservationJson(const Snapshot& V)
    {
        if(!Valid(V))return std::nullopt;
        static constexpr std::array<std::string_view,3> Modes={"windowed","borderless","fullscreen"};
        const std::string Quality=V.Quality<0?"custom":std::to_string(V.Quality);
        std::string J="{";
        const auto Put=[&J](std::string_view K,std::string_view S)
        {
            if(J.size()>1)J+=',';
            J+='"';J+=K;J+="\":\"";J+=S;J+='"';
        };
        // All values validated or produced from closed local vocabularies; no personal paths.
        Put("quality",Quality);Put("fps",StableFps(V.Fps));Put("fullscreen",Modes[V.WindowMode]);
        Put("deck",V.Deck);Put("profileId",V.ProfileId);
        return J+'}';
    }
}
