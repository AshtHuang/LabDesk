"""Isolate saves from the actual lab_state.txt and user's working files."""
import subprocess, tempfile, shutil, sys
from pathlib import Path
root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(dir=root) as tmp:
    shutil.copyfile(root/"sample.lab",tmp+"/sample.lab")
    exe = Path(tmp)/"inventory_tests.exe"
    test = "test_clock.cpp" if "--clock" in sys.argv else "test_inventory.cpp"
    subprocess.run(["g++","-std=c++11","-Wall","-Wextra","-pedantic","-static",
                    test,"lab_loan.cpp","inventory.cpp","loan.cpp","storage.cpp",
                    "-o",str(exe.relative_to(root))], cwd=root, check=True)
    subprocess.run([str(exe)],cwd=tmp,check=True)
