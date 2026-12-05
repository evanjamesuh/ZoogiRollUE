# Nov 25 (Claude): B372 crowd check shots (Ch2 stop 1 look)
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '378t ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
while not os.path.exists(r'C:\dev\ios\b377ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b377ios_status.txt').read(): time.sleep(20)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b378_shock,b378_c2m4,b378_c7m1,b378_c3m1,b378_c1m3,b378_c4m4,b378_c5m1,b378_c1m4"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
