# Nov 25 (Claude): B370 retest after the aim-tap change (tests only; gob370go waits for b370_go.txt)
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '370t ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b370_pad"])
hb('tests: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-140:])
