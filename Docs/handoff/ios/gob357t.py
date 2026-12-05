# Nov 23 (Claude): B357 test-only rerun after the loadout tweak
import subprocess
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b357_front"])
subprocess.run([py, r"C:\dev\ios\p5run.py", "b357_phone"])
