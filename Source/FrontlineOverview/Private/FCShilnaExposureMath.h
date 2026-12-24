#pragma once
#include <algorithm>
#include <cmath>
#include "FCAuthoredMap.h"

namespace FCShilnaExposureMath
{
    // Final board centimetres. Restrict changes to low, outside, inward-looking lenses.
    // Wide/scenery and ordinary interior views keep the installed tone curve exactly.
    inline constexpr double BoardX=11800.,BoardY=8850.;
    struct Vec {double X,Y,Z;};
    struct View {Vec Eye,Forward,Right,Up;double Fov,Aspect,GroundZ;};
    struct Decision {double Strength=0.,TerrainRatio=1.,Low=10.,High=90.;};
    inline double Smooth(double X){X=std::clamp(X,0.,1.);return X*X*(3.-2.*X);}
    inline bool Finite(Vec V){return std::isfinite(V.X)&&std::isfinite(V.Y)&&std::isfinite(V.Z);}
    inline bool PotentialOutside(Vec Eye,Vec Forward)
    {
        if(!Finite(Eye)||!Finite(Forward)||Forward.Z<-0.69||Forward.Z>0.04)return false;
        const double LocalBoardY=FCAuthoredMap::Desc().Y;
        const double Ox=std::abs(Eye.X)-BoardX,Oy=std::abs(Eye.Y)-LocalBoardY;
        if(std::max(Ox,Oy)<30.)return false;
        const double Dot=Ox>=Oy?-std::copysign(1.,Eye.X)*Forward.X:-std::copysign(1.,Eye.Y)*Forward.Y;
        return Dot>.18;
    }
    inline Decision Choose(const View& V)
    {
        Decision M;
        const double LocalBoardY=FCAuthoredMap::Desc().Y;
        if(!PotentialOutside(V.Eye,V.Forward)||!Finite(V.Right)||!Finite(V.Up)||
           !std::isfinite(V.Aspect)||!std::isfinite(V.Fov)||!std::isfinite(V.GroundZ)||
           V.Fov<=10.||V.Fov>=110.||V.Aspect<=.3||V.Aspect>=4.1)return M;
        const double H=std::tan(V.Fov*0.00872664625997165), Y=H/V.Aspect;
        const double Height=V.Eye.Z-V.GroundZ;
        if(Height<=6.)return M;
        double Covered=0.;
        // Analytically clip the vertical film gate at each of seven horizontal
        // samples. Each side inequality becomes linear because D.Z is negative.
        // This avoids entire histogram weight jumps at the horizon/ground seam.
        for(int I=0;I<7;++I)
        {
            const double A=((I+.5)*2./7.-1.)*H;
            const Vec D{V.Forward.X+A*V.Right.X,V.Forward.Y+A*V.Right.Y,V.Forward.Z+A*V.Right.Z};
            double Lo=-Y,Hi=Y;
            const auto Clip=[&](double Start,double Delta)
            {
                if(std::abs(Delta)<1.e-10)return Start>=0.&&Lo<=Hi;
                const double Root=-Start/Delta;
                if(Delta>0.)Lo=std::max(Lo,Root);else Hi=std::min(Hi,Root);
                return Lo<=Hi;
            };
            if(Clip(-D.Z,-V.Up.Z)&&
               Clip(-(V.Eye.X+BoardX)*D.Z+Height*D.X,-(V.Eye.X+BoardX)*V.Up.Z+Height*V.Up.X)&&
               Clip(-(BoardX-V.Eye.X)*D.Z-Height*D.X,-(BoardX-V.Eye.X)*V.Up.Z-Height*V.Up.X)&&
               Clip(-(V.Eye.Y+LocalBoardY)*D.Z+Height*D.Y,-(V.Eye.Y+LocalBoardY)*V.Up.Z+Height*V.Up.Y)&&
               Clip(-(LocalBoardY-V.Eye.Y)*D.Z-Height*D.Y,-(LocalBoardY-V.Eye.Y)*V.Up.Z-Height*V.Up.Y))
                Covered+=(Hi-Lo)/(2.*Y);
        }
        M.TerrainRatio=std::clamp(Covered/7.,0.,1.);
        const double Over=std::max(std::abs(V.Eye.X)-BoardX,std::abs(V.Eye.Y)-LocalBoardY);
        // Keep completely off-board empty views alone. In playable low edge shots, prevent
        // the earth wall/void majority from dominating the scene histogram.
        const double TooLittle=Smooth((M.TerrainRatio-.015)/.22);
        const double Glancing=Smooth((V.Forward.Z+.69)/.22)*Smooth((.04-V.Forward.Z)/.12);
        const double Ox=std::abs(V.Eye.X)-BoardX,Oy=std::abs(V.Eye.Y)-LocalBoardY;
        const double Inner=Ox>=Oy?-std::copysign(1.,V.Eye.X)*V.Forward.X:-std::copysign(1.,V.Eye.Y)*V.Forward.Y;
        const double EyeClear=Smooth((V.Eye.Z-V.GroundZ-6.)/155.);
        M.Strength=EyeClear*Smooth((Over-30.)/250.)*Glancing*Smooth((Inner-.18)/.35)*TooLittle*Smooth((.68-M.TerrainRatio)/.39);
        const double End=std::clamp(100.*(1.-M.TerrainRatio)+2.5,50.,83.);
        M.Low=10.+M.Strength*(End-10.);
        M.High=90.+M.Strength*8.;
        return M;
    }
}
