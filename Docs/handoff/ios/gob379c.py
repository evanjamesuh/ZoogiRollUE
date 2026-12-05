# Nov 26 (Claude): B379 boulder test
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '379t ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b379_boulder"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
