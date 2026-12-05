# Nov 25 (Claude): B372 crowd check shots (after B371 iOS)
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '372s ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
while not os.path.exists(r'C:\dev\ios\b371ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b371ios_status.txt').read(): time.sleep(20)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b372_neon,b372_cosmic,b372_tomb,b372_arabian,b372_volcanic"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
