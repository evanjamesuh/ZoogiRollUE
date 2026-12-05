# Nov 26 (Claude): B373 - boulder drill, lower Frozen peaks, daily trick shot once a day (tests already run: b373_drill, b373_mapB)
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b373go.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '373 ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('go -> ios'); subprocess.run([py, r"C:\dev\ios\b373ios.py"]); hb('ios done')
