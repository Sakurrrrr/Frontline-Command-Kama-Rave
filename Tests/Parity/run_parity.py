"""Compile and run independent portable parity probes; no editor, game build, cook, install or network.
Usage: py Tests/Parity/run_parity.py [--lan] [--workshop] [--tempo]
Compiler: initialized cl console, standard Visual Studio, clang++ or g++.
Temporary binaries are removed automatically. Pass/exit 0 requires all selected probes to pass.
"""
import argparse, os, pathlib, shutil, subprocess, sys, tempfile
ROOT=pathlib.Path(__file__).resolve().parents[2]
SRC=ROOT/'Source'/'FrontlineOverview'
FILES=ROOT/'Tests'/'Parity'
CAT=ROOT/'Content'/'CatalogPreview'
def compiler():
    if os.name=='nt':
        if shutil.which('cl'): return ('cl',os.environ.copy())
        vswhere=pathlib.Path(os.environ.get('ProgramFiles(x86)','C:/Program Files (x86)'))/'Microsoft Visual Studio'/'Installer'/'vswhere.exe'
        if vswhere.is_file():
            install=subprocess.check_output([str(vswhere),'-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'],text=True).strip()
            vcvars=pathlib.Path(install)/'VC/Auxiliary/Build/vcvars64.bat'
            if install and vcvars.is_file():
                cmd='call "'+str(vcvars)+'" >nul && set'
                r=subprocess.run(cmd,shell=True,capture_output=True,encoding='mbcs',errors='replace',check=True)
                env=dict(os.environ);env.update(dict(line.split('=',1) for line in r.stdout.splitlines() if '=' in line and not line.startswith('=')))
                cl=shutil.which('cl.exe',path=env.get('Path',env.get('PATH','')))
                if cl:return (cl,env)
    for c in ('clang++','g++'):
        if shutil.which(c): return (c,os.environ.copy())
    raise RuntimeError('No C++17-capable compiler found.')
def run():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--lan',action='store_true');ap.add_argument('--workshop',action='store_true');ap.add_argument('--tempo',action='store_true');o=ap.parse_args()
    c,env=compiler()
    jobs=[('common','CommonParityTest.cpp',[]),('match-launch','MatchLaunchParity.cpp',[])]
    if o.lan:
        world=[SRC/'Private'/'FCShilnaWater.cpp',SRC/'Private'/'FCShilnaForestMap.cpp']
        jobs.extend([('lan','LanParityTest.cpp',world),('wrecks','VehicleWreckKnowledgeTest.cpp',world),('two-boards','TwoBoardSelectionTest.cpp',world)])
    if o.workshop: jobs.append(('workshop','WorkshopParityTest.cpp',[]))
    if o.tempo:
        tempo_src=str(FILES/'MovementTempoTest.cpp')
        with tempfile.TemporaryDirectory(prefix='FC_Tempo_') as t:
            if pathlib.Path(c).name.lower() in ('cl','cl.exe'):
                args=[c,'/nologo','/Zs','/utf-8','/std:c++17','/Zc:__cplusplus','/I'+str(SRC/'Public'),'/I'+str(SRC/'Private'),tempo_src]
            else: args=[c,'-std=c++17','-fsyntax-only','-I'+str(SRC/'Public'),'-I'+str(SRC/'Private'),tempo_src]
            subprocess.run(args,cwd=t,env=env,check=True)
            print('PASS 568 card speeds exactly x0.5; shared faction mapping and fallback; legacy 430 -> 215',flush=True)
        expanded_src=str(FILES/'ExpandedIdentityTest.cpp')
        with tempfile.TemporaryDirectory(prefix='FC_ExpandedIds_') as t:
            if pathlib.Path(c).name.lower() in ('cl','cl.exe'):
                args=[c,'/nologo','/Zs','/utf-8','/std:c++20','/Zc:__cplusplus','/I'+str(SRC/'Public'),'/I'+str(SRC/'Private'),expanded_src]
            else: args=[c,'-std=c++20','-fsyntax-only','-I'+str(SRC/'Public'),'-I'+str(SRC/'Private'),expanded_src]
            subprocess.run(args,cwd=t,env=env,check=True)
            print('PASS stable identity compile-time coverage 568 cards, including original 358',flush=True)
    for label,filename,extra in jobs:
        with tempfile.TemporaryDirectory(prefix='FC_Parity_') as t:
            out=pathlib.Path(t)/('probe.exe' if os.name=='nt' else 'probe')
            sources=[str(FILES/filename),*map(str,extra)]
            cxxstd='c++20' if label in ('wrecks','two-boards') else 'c++17'
            if pathlib.Path(c).name.lower() in ('cl','cl.exe'):
                cmd=[c,'/nologo','/utf-8','/EHsc','/bigobj','/std:'+cxxstd,'/Zc:__cplusplus','/I'+str(SRC/'Public'),'/I'+str(SRC/'Private'),*sources,'/Fe:'+str(out)]
            else:cmd=[c,'-std='+cxxstd,'-I'+str(SRC/'Public'),'-I'+str(SRC/'Private'),*sources,'-o',str(out)]
            print('BUILD '+label,flush=True);subprocess.run(cmd,cwd=t,env=env,check=True)
            print('RUN '+label,flush=True);subprocess.run([str(out),str(CAT/'ue-cards.csv'),str(CAT/'ue-hq.csv')],cwd=t,env=env,check=True)
if __name__=='__main__':
    try: run()
    except Exception as e: print('FAIL:',e,file=sys.stderr);sys.exit(1)
