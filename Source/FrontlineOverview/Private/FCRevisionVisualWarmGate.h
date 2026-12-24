#pragma once
#if !UE_BUILD_SHIPPING
#include "ImageUtils.h"
#include "ShaderCompiler.h"
namespace FCRevisionVisualWarmGate
{
inline bool HasPendingShaders()
{
    return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
}
inline bool IsGreenShilnaField(const FString& File, double& Share)
{
    // This test camera looks at a known meadow, not an arbitrary scene; the
    // real meadow passed >96% and the default gray fallback passed <3%.
    FImage Img;
    if(!FImageUtils::LoadImage(*File,Img)||Img.Format!=ERawImageFormat::BGRA8||
       Img.NumSlices!=1||Img.SizeX<640||Img.SizeY<400)return false;
    const auto P=Img.AsBGRA8();
    if(P.Num()!=int64(Img.SizeX)*Img.SizeY)return false;
    int32 Green=0,Total=0;
    for(int32 Y=int32(.18*Img.SizeY);Y<int32(.82*Img.SizeY);Y+=8)
        for(int32 X=int32(.08*Img.SizeX);X<int32(.90*Img.SizeX);X+=8)
        {
            const FColor C=P[int64(Y)*Img.SizeX+X];
            ++Total;
            Green+=int32(C.G)>int32(C.B)+17&&int32(C.G)+5>int32(C.R);
        }
    Share=Total?double(Green)/Total:0.;
    return Share>=.40;
}
}
#endif