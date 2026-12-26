#pragma once
#include <array>
#include <string_view>

// Sequential fictional story reading; not tied to mission results or match settings.
namespace FCCampaignProgress
{
    inline constexpr int StageCount=12;
    inline constexpr std::string_view Prefix="FC_CAMPAIGN_READING_V2:";
    inline constexpr bool Valid(int I){return I>=0&&I<StageCount;}
    inline constexpr bool CanView(int Candidate,int Unlocked)
    {
        return Valid(Candidate)&&Valid(Unlocked)&&Candidate<=Unlocked;
    }
    inline constexpr int Parse(std::string_view Record)
    {
        if(Record.size()!=Prefix.size()+3 || Record.substr(0,Prefix.size())!=Prefix ||
           Record.back()!='\n')return 0;
        const char A=Record[Prefix.size()],B=Record[Prefix.size()+1];
        if(A<'0'||A>'9'||B<'0'||B>'9')return 0;
        const int I=10*(A-'0')+(B-'0');
        return Valid(I)?I:0;
    }
    inline constexpr auto Encode(int Highest)
    {
        std::array<char,Prefix.size()+3> Record{};
        for(size_t I=0;I<Prefix.size();++I)Record[I]=Prefix[I];
        const int I=Valid(Highest)?Highest:0;
        Record[Prefix.size()]=char('0'+I/10);
        Record[Prefix.size()+1]=char('0'+I%10);
        Record.back()='\n';
        return Record;
    }
    inline constexpr int Advance(int Current,int Unlocked)
    {
        return Valid(Unlocked)&&Current==Unlocked&&Current+1<StageCount ? Unlocked+1 : Unlocked;
    }
}
