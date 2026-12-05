# Nov 28 (Claude): B387 frost mites - five swarms + tip + menu; test then iOS
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b387go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b385_mites,b384_guide"])
st = open(r'C:\dev\ios\p5_status.txt').read(); lg = open(r'C:\dev\ios\p5_b385_mites.log', errors='ignore').read()
if not ('BUILD_RC=0' in st and 'DRILL mites cam: swarm close-up' in lg and 'scatters' in lg and 'DRILL mites over' in lg): raise SystemExit
subprocess.run([py, r"C:\dev\ios\b387ios.py"])
