# Nov 26 (Claude): B380 iOS retry after the -Wshadow fix
import subprocess, time
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '380i ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
hb('ios retry'); subprocess.run([py, r"C:\dev\ios\b380ios.py"]); hb('ios done')
