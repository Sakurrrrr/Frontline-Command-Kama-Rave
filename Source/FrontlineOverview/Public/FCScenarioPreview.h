#pragma once
#include "FCMatchContract.h"
#include "FCScenarioPreviewData.h"
#include <array>
#include <optional>

namespace FCScenarioPreview
{
    inline constexpr std::size_t Count=FCMatch::Worlds.size();
    using InstalledSet=std::array<bool,Count>;
    inline constexpr bool ValidIndex(int I){return I>=0&&I<static_cast<int>(Count);}
    static_assert(Count==Stats.size());

    enum class Status { Installed, Missing, ConfirmReplacement };
    struct Picker
    {
        InstalledSet Available{};
        int Selected=0;
        bool Confirmed=false;

        void Begin(int Preferred,InstalledSet Installed)
        {
            Available=Installed;
            Selected=ValidIndex(Preferred)?Preferred:0;
            Confirmed=ValidIndex(Preferred)&&Available[Preferred];
            if(!Confirmed)
                for(int I=0;I<static_cast<int>(Count);++I)
                    if(Available[I]){Selected=I;break;}
        }

        bool Show(int I)
        {
            if(!ValidIndex(I))return false;
            Selected=I;
            Confirmed=Available[I];
            return true;
        }

        bool Present(int I) const
        {
            return ValidIndex(I)&&Available[I];
        }

        Status SelectedStatus() const
        {
            if(!Present(Selected))return Status::Missing;
            return Confirmed?Status::Installed:Status::ConfirmReplacement;
        }

        std::optional<FCMatch::World> Choice() const
        {
            if(SelectedStatus()!=Status::Installed)return std::nullopt;
            return static_cast<FCMatch::World>(Selected);
        }

        void SetPresent(int I,bool OnDisk)
        {
            if(!ValidIndex(I))return;
            Available[I]=OnDisk;
            if(Selected==I&&!OnDisk)Confirmed=false;
        }

        std::optional<FCMatch::World> CheckedLaunch(bool SelectedPackageExists)
        {
            if(!Choice())return std::nullopt;
            if(!SelectedPackageExists){SetPresent(Selected,false);return std::nullopt;}
            return Choice();
        }
    };
}
