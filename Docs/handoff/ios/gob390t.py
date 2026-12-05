# Nov 28 (Claude): B390 map creatures - editor build + 7 creature tests (look before iOS)
import subprocess, os
try: os.close(os.open(r'C:\dev\ios\b390t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b390_imps,b390_scarabs,b390_wisps,b390_bots,b390_sprites,b390_leeches,b390_motes"])
