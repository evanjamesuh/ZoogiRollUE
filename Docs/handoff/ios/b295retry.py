# Nov 15 (Claude): B295 iOS retry - the first run had a bad Mac login (sed turned user294974 into user295974). Login fixed in b295ios.py;
# move the b295ios guards aside (not deleted) and run it again. The Mac was idle, so nothing to kill.
import subprocess, os, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '295retry ' + s + '\n')
stamp = time.strftime('%H%M%S')
for f in ('b295ios.lock', 'b295ios.started', 'b295ios_status.txt'):
    p = os.path.join(r'C:\dev\ios', f)
    if os.path.exists(p): os.rename(p, p + '.badlogin' + stamp)
hb('guards moved -> rerun b295ios')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
subprocess.run([py, r'C:\dev\ios\b295ios.py'])
hb('rerun done')
