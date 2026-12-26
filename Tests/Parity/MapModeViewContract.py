"""Run native board/UI/deck parity regression without an engine build or network.
Usage: py -B Tests/Parity/MapModeViewContract.py
"""
from pathlib import Path
import tempfile, subprocess, sys
sys.dont_write_bytecode = True
from run_parity import compiler, SRC, FILES
def main():
    cc, env = compiler()
    with tempfile.TemporaryDirectory(prefix="FrontlineMapModeView_") as tmp:
        src = str(FILES / "MapModeViewContract.cpp")
        out = str(Path(tmp) / "MapModeViewContract.exe")
        cl = Path(cc).name.lower() in ("cl","cl.exe")
        args = ([cc,"/nologo","/utf-8","/EHsc","/bigobj","/std:c++20","/Zc:__cplusplus",
                 "/I"+str(SRC/"Public"),"/I"+str(SRC/"Private"),src,"/Fe:"+out] if cl else
                [cc,"-std=c++20","-I"+str(SRC/"Public"),"-I"+str(SRC/"Private"),src,"-o",out])
        subprocess.run(args,cwd=tmp,env=env,check=True)
        subprocess.run([out],cwd=tmp,check=True)
if __name__=="__main__":
    main()
