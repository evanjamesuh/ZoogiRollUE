# Nov 28 (Claude): B391 iOS - penguins in play (editor test 14:49)
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b391i.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\b391ios.py"])
