# Nov 28 (Claude): B388 iOS retry after freeing disk space (editor test already CLEARED 10:51)
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b388i.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\b388ios.py"])
