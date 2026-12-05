# Nov 27 (Claude): B382 - lava guardian on the edge: editor build + golem test (look at the film before iOS)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b382t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem"])
