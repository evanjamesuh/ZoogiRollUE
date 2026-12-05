# Nov 25 (Claude): B372 crowd check shots (Ch2 stop 1 look)
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '378v ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
while not os.path.exists(r'C:\dev\ios\b377ios_status.txt') or 'DONE' not in open(r'C:\dev\ios\b377ios_status.txt').read(): time.sleep(20)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b378_shockh"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
st = open(r'C:\dev\ios\p5_status.txt').read()
lg = open(r'C:\dev\ios\p5_b378_shockh.log', errors='ignore').read()
if 'BUILD_RC=0' in st and 'DRILL shock over: CLEARED' in lg and 'NEW POWER: REACTION' not in lg:
    open(r'C:\dev\ios\b378_go.txt', 'w').write('go\n'); hb('shock ok -> b378_go written')
else: hb('shock check FAILED - no go')
