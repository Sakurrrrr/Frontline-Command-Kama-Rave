"""Compile/run only generic synthetic movement and UI probes (no UE or game)."""
import argparse
import os
from pathlib import Path

import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from run_parity import compiler, SRC, FILES

JOBS = {
    "receipt": "BoardWaypointReceiptTest.cpp",
    "route-mode": "BoardRouteModeTest.cpp",
    "camera": "IndependentShopCameraQA.cpp",
    "turn": "IndependentPieceTurnQA.cpp",
    "detour": "IndependentLocalWalkQA.cpp",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jobs", nargs="*", metavar="JOB")
    args = parser.parse_args()
    if set(args.jobs)-set(JOBS): parser.error("unknown neutral probe; choose from "+", ".join(JOBS))
    tool, env = compiler()
    for job in args.jobs or JOBS:
        with tempfile.TemporaryDirectory(prefix="FC_Neutral_QA_") as tmp:
            src = FILES / JOBS[job]
            out = Path(tmp) / ("probe.exe" if os.name == "nt" else "probe")
            if Path(tool).name.lower() in ("cl", "cl.exe"):
                flags = ["/nologo","/utf-8","/EHsc","/std:c++20","/Zc:__cplusplus",
                         "/I"+str(SRC/"Public"), "/I"+str(SRC/"Private"), str(src), "/Fe:"+str(out)]
            else:
                flags = ["-std=c++20","-I"+str(SRC/"Public"),"-I"+str(SRC/"Private"),str(src),"-o",str(out)]
            subprocess.run([tool,*flags], env=env, cwd=tmp, check=True, timeout=100)
            print("RUN", job, flush=True)
            subprocess.run([str(out)], env=env, cwd=tmp, check=True, timeout=30)

if __name__ == "__main__":
    main()