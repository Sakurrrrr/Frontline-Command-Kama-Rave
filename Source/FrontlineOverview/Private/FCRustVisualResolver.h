#pragma once
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "FCRustUnitVisualAliases.h"

// The imported art key is derived only from the reviewed stable roster alias.
// All three clients (solo/display replica, LAN asset, preview) bind the exact
// same object; use the corresponding base asset off the miniature Shilna field.
namespace FCRustVisualResolver
{
    inline bool HasFieldVariant(int32 Slot,bool bBuiltin)
    {
        if(bBuiltin)return Slot==13||Slot==16;
        switch(Slot){case 1:case 3:case 4:case 7:case 10:case 48:case 50:case 52:case 60:case 63:case 64:case 68:return true;default:return false;}
    }
    inline FString FieldMeshPath(int32 Slot,bool bBuiltin,const TCHAR* Suffix=TEXT(""))
    {
        const FString Name=FString::Printf(TEXT("SM_SR_%s%03d%s"),bBuiltin?TEXT("B"):TEXT("V"),Slot,Suffix);
        return FString::Printf(TEXT("/Game/Frontline/ShilnaFieldRevision/Units/%s.%s"),*Name,*Name);
    }
    struct FReference
    {
        int32 ArtLocal=INDEX_NONE,Slot=INDEX_NONE;
        bool bBuiltin=false,bFieldVariant=false;
        FString NativePath,FieldPath;
        bool IsKnown() const{return Slot>=0&&!NativePath.IsEmpty();}
        FString ExpectedPath(bool bField=true) const{return bField&&bFieldVariant?FieldPath:NativePath;}
        bool PackageAvailable(bool bField=true) const
        {
            return IsKnown()&&FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(ExpectedPath(bField)));
        }
    };
    inline FReference Describe(int32 Group,int32 Local)
    {
        FReference R;
        R.ArtLocal=FCExpanded::Art(Local);
        R.Slot=FCRustUnitVisual::KnownSource(Group,Local);
        if(R.Slot<0)return R;
        R.bBuiltin=FCRustUnitVisual::UsesBuiltin(Group,Local);
        R.bFieldVariant=HasFieldVariant(R.Slot,R.bBuiltin);
        const FString Name=FString::Printf(TEXT("%s%03d"),R.bBuiltin?TEXT("SM_RustBuiltin_"):TEXT("SM_RustUnit_"),R.Slot);
        R.NativePath=FString::Printf(TEXT("/Game/Frontline/Units/%s/%s/%s/StaticMeshes/%s.%s"),
            R.bBuiltin?TEXT("RustBuiltin"):TEXT("RustVisual"),*Name,*Name,*Name,*Name);
        if(R.bFieldVariant)R.FieldPath=FieldMeshPath(R.Slot,R.bBuiltin);
        return R;
    }
    struct FResolved
    {
        UStaticMesh* Mesh=nullptr;
        FString Path;
        int32 Slot=INDEX_NONE;
        bool bBuiltin=false,bFieldRemesh=false;
    };
    inline FResolved Load(int32 Group,int32 Local,bool bField)
    {
        const auto R=Describe(Group,Local);
        FResolved Out{nullptr,R.ExpectedPath(bField),R.Slot,R.bBuiltin,bField&&R.bFieldVariant};
        if(!R.PackageAvailable(bField))return Out;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Out.Path);
        // No guessed neighboring mesh, fallback class or redirected alias when a model is missing.
        if(!IsValid(Mesh)||Mesh->GetPathName()!=Out.Path)return Out;
        const FBox B=Mesh->GetBoundingBox();
        if(!B.IsValid||B.Min.ContainsNaN()||B.Max.ContainsNaN()||B.GetSize().GetMax()<1.)return Out;
        Out.Mesh=Mesh;
        return Out;
    }
}
