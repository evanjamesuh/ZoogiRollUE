# Nov 28 (Claude): B396 frosti bolt faces - editor build + test (look before iOS)
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b396t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b396_ep1,b396_ch1"])
