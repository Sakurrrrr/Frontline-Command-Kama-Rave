#pragma once
#include "FCExpandedCards.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Immutable game metadata schema. No faction mapping or access to gameplay/profile state.
namespace FCCatalogData
{
    inline constexpr std::size_t MaxFileSize=64*1024;
    inline constexpr std::size_t MaxRowBytes=512;
    inline constexpr int TotalIds=FCExpanded::Total, HQId=336, HQLocalId=48;
    inline constexpr std::string_view Header="---,CardId,LocalId,DisplayName,Faction,Role,PointCost,CardLimit";
    enum class Error { None, Size, Header, Field, Count, Duplicate, Mapping };
    struct Entry {int Id, Local, Price, Stock; std::string Label, Role;};
    struct Table {Error Problem=Error::None; int Line=0; std::vector<Entry> Rows; explicit operator bool() const {return Problem==Error::None;}};

    inline bool Integer(std::string_view S,int Max,int& Out)
    {
        if(S.empty()||S.size()>9||(S.size()>1&&S.front()=='0'))return false;
        int N=0;
        for(char C:S)
        {
            if(C<'0'||C>'9')return false;
            N=N*10+C-'0'; // 9 digits fit signed int.
        }
        if(N>Max)return false;
        Out=N;
        return true;
    }

    inline int ExpectedLocal(int Global)
    {
        return FCExpanded::ExpectedLocal(Global);
    }

    inline bool SafeText(std::string_view S,std::size_t Max)
    {
        if(S.empty()||S.size()>Max||S.front()==' '||S.back()==' '||
            S.front()=='='||S.front()=='+'||S.front()=='-'||S.front()=='@')return false;
        for(std::size_t I=0;I<S.size();)
        {
            const auto A=static_cast<unsigned char>(S[I++]);
            std::uint32_t C=0, Minimum=0;
            unsigned Remaining=0;
            if(A<128)C=A;
            else if(A>=0xC2&&A<0xE0){C=A&31;Remaining=1;Minimum=0x80;}
            else if(A>=0xE0&&A<0xF0){C=A&15;Remaining=2;Minimum=0x800;}
            else if(A>=0xF0&&A<=0xF4){C=A&7;Remaining=3;Minimum=0x10000;}
            else return false;
            if(I+Remaining>S.size())return false;
            for(unsigned B=0;B<Remaining;++B)
            {
                const auto T=static_cast<unsigned char>(S[I++]);
                if((T&0xC0)!=0x80)return false;
                C=(C<<6)|(T&63);
            }
            if(C<Minimum||C>0x10FFFF||(C>=0xD800&&C<=0xDFFF))return false;
            if(C<0x20||(C>=0x7F&&C<=0x9F)||(C>=0x2028&&C<=0x202E)||
                (C>=0x2066&&C<=0x2069)||(C>=0x200B&&C<=0x200F)||C==0x061C||C==0xFEFF||C=='"')return false;
        }
        return true;
    }

    inline bool Fields(std::string_view Row,std::array<std::string_view,8>& V)
    {
        if(Row.empty()||Row.size()>MaxRowBytes||Row.find('"')!=std::string_view::npos)return false;
        for(std::size_t I=0;I<V.size();++I)
        {
            const auto P=Row.find(',');
            if((P==std::string_view::npos)!=(I==V.size()-1))return false;
            V[I]=Row.substr(0,P);
            if(P!=std::string_view::npos)Row.remove_prefix(P+1);
        }
        return true;
    }

    inline Table Parse(std::string_view Bytes,bool HQ)
    {
        const auto Fail=[](Error E,int N){return Table{E,N,{}};};
        if(Bytes.empty()||Bytes.size()>MaxFileSize)return Fail(Error::Size,0);
        if(Bytes.substr(0,3)=="\xEF\xBB\xBF")Bytes.remove_prefix(3);
        const int Expected=HQ?1:TotalIds-1;
        Table Result;
        Result.Rows.reserve(Expected);
        std::array<bool,TotalIds> Seen{};
        int Line=0;
        while(!Bytes.empty())
        {
            ++Line;
            const auto Break=Bytes.find('\n');
            auto R=Bytes.substr(0,Break);
            if(!R.empty()&&R.back()=='\r'&&Break!=std::string_view::npos)R.remove_suffix(1);
            if(Break==std::string_view::npos)Bytes={};
            else Bytes.remove_prefix(Break+1);
            if(Line==1)
            {
                if(R!=Header)return Fail(Error::Header,Line);
                continue;
            }
            if(Line>Expected+1)return Fail(Error::Count,Line);
            std::array<std::string_view,8> F;
            Entry C{};
            if(!Fields(R,F)||F[0]!=F[1]||!Integer(F[1],TotalIds-1,C.Id)||!Integer(F[2],FCExpanded::Capacity-1,C.Local)||
               !Integer(F[6],99999,C.Price)||!Integer(F[7],9999,C.Stock)||C.Price<=0||C.Stock<=0||
               !SafeText(F[3],240)||!F[4].empty()||(!HQ&&!SafeText(F[5],80))||(HQ&&!F[5].empty()))
                return Fail(Error::Field,Line);
            if((C.Id==HQId)!=HQ||C.Local!=ExpectedLocal(C.Id))return Fail(Error::Mapping,Line);
            if(Seen[C.Id])return Fail(Error::Duplicate,Line);
            Seen[C.Id]=true;
            C.Label.assign(F[3]);
            C.Role.assign(F[5]);
            Result.Rows.push_back(std::move(C));
        }
        if(Line!=Expected+1)return Fail(Error::Count,Line);
        return Result;
    }
}
