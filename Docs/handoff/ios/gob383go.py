# Nov 27 (Claude): B383 - gate slab (no golem), guardian far edge, no empty CPU pin: test, then iOS
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b383go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem"])
st = open(r'C:\dev\ios\p5_status.txt').read(); lg = open(r'C:\dev\ios\p5_b380_golem.log', errors='ignore').read()
if not ('BUILD_RC=0' in st and 'DRILL golem over: CLEARED' in lg and 'lava guardian moved to the far edge' in lg): raise SystemExit
subprocess.run([py, r"C:\dev\ios\b383ios.py"])
