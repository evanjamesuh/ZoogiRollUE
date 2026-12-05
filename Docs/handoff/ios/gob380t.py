# Nov 26 (Claude): B380 tests
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '380t ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r"C:\dev\ios\p5run.py", "b380_golem,b380_hex,b380_map8"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
