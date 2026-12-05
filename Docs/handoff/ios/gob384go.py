# Nov 27 (Claude): B384 story guide - text past the portrait; test then iOS
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b384go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b384_guide"])
st = open(r'C:\dev\ios\p5_status.txt').read(); lg = open(r'C:\dev\ios\p5_b384_guide.log', errors='ignore').read()
if not ('BUILD_RC=0' in st and 'STORY GUIDE done' in lg): raise SystemExit
subprocess.run([py, r"C:\dev\ios\b384ios.py"])
