#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

// Self-contained little-endian geometry reader. No object references or gameplay inputs.
namespace FCCascade {
struct Index {int Slot,Offset,Packed,Raw;std::uint32_t Check;};
inline constexpr Index Catalog[]={
#include "FCCascadeIndex.inl"
};
inline const Index* Find(int Slot){
    int A=0,B=int(sizeof(Catalog)/sizeof(Index));
    while(A<B){
        const int M=(A+B)/2;
        if(Catalog[M].Slot==Slot)return &Catalog[M];
        if(Catalog[M].Slot<Slot)A=M+1;else B=M;
    }
    return nullptr;
}
struct Header {int Slot,Count;float Bounds[6];};
struct Part {int Kind,Flags,Count;float Pivot[3],Radius;};
struct Face {float P[3][3];unsigned char Color[4];};
static_assert(sizeof(Header)==32&&sizeof(Part)==28&&sizeof(Face)==40);
struct Piece {
    Part Info{};
    const unsigned char* Data=nullptr;
    Face Triangle(int I)const{
        Face F;
        std::memcpy(&F,Data+sizeof(F)*I,sizeof(F));
        return F;
    }
};
struct Layout {
    Header Head{};
    Piece Parts[24]{};
    bool Parse(const unsigned char* Data,int Size,int Slot){
        if(!Data||Size<int(sizeof(Header)))return false;
        std::memcpy(&Head,Data,sizeof(Header));
        const bool Heli=Slot>=3000;
        if(Head.Slot!=Slot||Head.Count<(Heli?2:5)||Head.Count>(Heli?3:24))return false;
        int At=sizeof(Header);
        for(int K=0;K<3;++K)
            if(!(Head.Bounds[K]>-10000&&Head.Bounds[K]<Head.Bounds[K+3]&&Head.Bounds[K+3]<10000))return false;
        int Wheels=0;
        for(int I=0;I<Head.Count;++I){
            Part& P=Parts[I].Info;
            if(Size-At<int(sizeof(P)))return false;
            std::memcpy(&P,Data+At,sizeof(P));At+=sizeof(P);
            const int Expected=I==0?0:Heli?4:I==1&&P.Kind==1?1:I==2&&Parts[1].Info.Kind==1?2:3;
            if(P.Kind!=Expected||P.Count<1||P.Count>20000||P.Count>(Size-At)/int(sizeof(Face)))return false;
            for(float X:P.Pivot)if(!(std::abs(X)<10000))return false;
            if(P.Kind==3){
                if(!(P.Radius>.01f&&P.Radius<500.f)||P.Flags<0||P.Flags>2)return false;
                ++Wheels;
            }
            Parts[I].Data=Data+At;
            At+=int(sizeof(Face))*P.Count;
            for(int J=0;J<P.Count;++J){
                const Face F=Parts[I].Triangle(J);
                for(const auto& Point:F.P)for(int K=0;K<3;++K)
                    if(!(Point[K]>=Head.Bounds[K]-.01f&&Point[K]<=Head.Bounds[K+3]+.01f))return false;
            }
        }
        return At==Size&&(Heli||(Wheels>=4&&Wheels<=16&&Wheels%2==0));
    }
};
}