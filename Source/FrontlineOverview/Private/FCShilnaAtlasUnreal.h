#pragma once
#include "FCShilnaAtlas.h"
#include "Engine/Texture2D.h"
namespace FCShilnaAtlas
{
inline UTexture2D* MakeTexture(FCAuthoredMap::Id Map=FCAuthoredMap::Active())
{
    const auto D=Dimensions(Map);
    const FColor Colors[]={FColor(19,42,38),FColor(38,72,48),FColor(24,77,105),FColor(154,125,78)};
    TArray64<uint8> Bytes;
    Bytes.SetNumUninitialized(D.X*D.Y*4);
    for(int Y=0;Y<D.Y;++Y)for(int X=0;X<D.X;++X)
    {
        const FColor C=Colors[Sample({X,Y},Map)];
        const int I=(Y*D.X+X)*4;
        Bytes[I]=C.B;Bytes[I+1]=C.G;Bytes[I+2]=C.R;Bytes[I+3]=255;
    }
    return UTexture2D::CreateTransient(D.X,D.Y,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(Bytes.GetData(),Bytes.Num()));
}
}
