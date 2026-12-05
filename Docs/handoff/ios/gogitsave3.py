# Dec 5 (Claude): launcher for git_save3.py (one run only)
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\gitsave3.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
subprocess.run([r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe", r"C:\dev\ios\git_save3.py"])
