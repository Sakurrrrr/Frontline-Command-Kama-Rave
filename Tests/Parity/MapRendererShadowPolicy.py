"""Verify the shipped match-map shadow selector without changing renderer state or starting UE."""
from pathlib import Path
import tempfile, subprocess, os, re
root=Path(__file__).resolve().parents[2]
src=root/'Source/FrontlineOverview/Private'
cpp=(src/'FCShilnaStaticShadowCache.cpp').read_text(encoding='utf-8')
header=(src/'FCShilnaShadowProfile.h').read_text(encoding='utf-8')
ui=(src/'FCMenuNative.cpp').read_text(encoding='utf-8')
assert 'inline constexpr bool DefaultPerformance=true;' in header
assert 'GConfig->GetBool(Section,Key,Value,GGameUserSettingsIni)' in header
assert 'C->Set(1024,Layer,ShilnaShadowTag)' in cpp and 'C->Unset(Layer,ShilnaShadowTag)' in cpp
assert ui.count('Тени карт:')==2 and ui.count('Шильна и Атня: немного мягче')==1
selector=cpp[cpp.index('IConsoleVariable* FindStockShilnaShadowMap'):cpp.index('\n}\n}\n#endif\n')+2]
stub=r'''
#include "FCBoardEnvironment.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
using FString=std::string;using TCHAR=char;
#define TEXT(x) x
enum class EWorldType {Game,Editor};
enum {NM_Standalone,NM_ListenServer,NM_Client,NM_DedicatedServer};
enum class ERHIInterfaceType{D3D12,Other};
enum class ERHIFeatureLevel{SM6,Other};
ERHIInterfaceType rhi=ERHIInterfaceType::D3D12;auto RHIGetInterfaceType(){return rhi;}
auto GMaxRHIFeatureLevel=ERHIFeatureLevel::SM6;
struct UPackage{FString map;FString GetName()const{return map;}};
struct UWorld{UPackage pkg;EWorldType WorldType=EWorldType::Game;int mode=0;int GetNetMode(){return mode;}UPackage* GetPackage(){return &pkg;}};
namespace FCBoardEnvironment{const Descriptor* ForWorld(UWorld* W){return FindPackage(W->GetPackage()->GetName(),false);}}
namespace FCShilnaShadowProfile{bool value=true;bool WantsPerformance(){return value;}}
namespace FCommandLine{const char* s="";const char* Get(){return s;}}
namespace FParse{bool Param(const char* args,const char* key){return strstr(args,key)!=nullptr;}}
namespace FMath{bool IsNearlyEqual(float a,float b){return fabs(a-b)<1.e-6;}}
enum{ECVF_SetByConstructor=0,ECVF_SetByScalability=1,ECVF_SetByMask=255,Override=9};
struct IConsoleVariable{float v;int p=1;int GetInt()const{return (int)v;}float GetFloat()const{return v;}int GetFlags()const{return p;}};
struct IConsoleManager{std::map<std::string,IConsoleVariable> keys;
static IConsoleManager& Get(){static IConsoleManager m;return m;}IConsoleVariable* FindConsoleVariable(const char* n){auto i=keys.find(n);return i==keys.end()?nullptr:&i->second;}};
'''
main=r'''
int main(){
 const char* maps[]={"/Game/Frontline/Maps/FullPort/ShilnaMatchPlus","/Game/Frontline/Maps/FullPort/AtnyaMatch","/Game/Frontline/Maps/FullPort/FrontlineMainMenu"};
 const char* commands[]={"","-RenderOffScreen","-RenderOffScreen -FCMapPerformanceCapture"};
 auto& k=IConsoleManager::Get().keys;
 k={{"r.Shadow.MaxCSMResolution",{2048}},{"r.Shadow.Virtual.Enable",{0}},{"r.Nanite",{1}},{"r.Shadow.CSMCaching",{0}},{"r.Shadow.DistanceScale",{1}}};
 UWorld w; size_t tests=0;
 for(int m=0;m<3;m++)for(int n=0;n<4;n++)for(int c=0;c<3;c++)for(int renderer=0;renderer<3;renderer++)
 for(int state=0;state<11;state++)for(int pref=0;pref<2;pref++)for(int editor=0;editor<2;editor++){
  auto saved=k;w.pkg.map=maps[m];w.mode=n;w.WorldType=editor?EWorldType::Editor:EWorldType::Game;
  FCommandLine::s=commands[c];rhi=renderer==1?ERHIInterfaceType::Other:ERHIInterfaceType::D3D12;
  GMaxRHIFeatureLevel=renderer==2?ERHIFeatureLevel::Other:ERHIFeatureLevel::SM6;FCShilnaShadowProfile::value=!!pref;
  switch(state){case 0:break;case 1:k["r.Shadow.MaxCSMResolution"].p=0;break;case 2:k["r.Shadow.MaxCSMResolution"].v=512;break;
    case 3:k["r.Shadow.MaxCSMResolution"].p=Override;break;case 4:k["r.Shadow.Virtual.Enable"].v=1;break;
    case 5:k["r.Nanite"].v=0;break;case 6:k["r.Shadow.CSMCaching"].v=1;break;case 7:k["r.Shadow.DistanceScale"].v=.7f;break;
    case 8:k.erase("r.Shadow.MaxCSMResolution");break;case 9:k.erase("r.Shadow.Virtual.Enable");break;
    case 10:k.erase("r.Nanite");break;}
  assert((FindStockShilnaShadowMap(w)!=nullptr)==(m<2&&n!=3&&c!=1&&renderer==0&&state<=1&&pref&&!editor));tests++;k=saved;
 }
 printf("%zu/ %zu compiled selector scenarios PASS; fallback, restore and menu contracts PASS\n",tests,tests);
}'''
vc=next((Path(os.environ['ProgramFiles'])/'Microsoft Visual Studio').glob('*/**/VC/Auxiliary/Build/vcvars64.bat'))
with tempfile.TemporaryDirectory() as work:
    a=Path(work);(a/'check.cpp').write_text(stub+'\n'+selector+'\n'+main,encoding='utf-8')
    (a/'run.cmd').write_text(f'@echo off\ncall "{vc}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /EHsc /std:c++17 /I"{src.parent / "Public"}" check.cpp /Fe:probe.exe && probe.exe\n',encoding='utf-8')
    subprocess.run(['cmd','/d','/c','run.cmd'],cwd=a,check=True)
