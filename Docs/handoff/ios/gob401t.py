# Nov 29 (Claude): B401 - import the Vex / titan wraps + the stone giant (editor closed), editor build + tests
import subprocess, os, time, sys
try: os.close(os.open(r'C:\dev\ios\b401t.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
H = r'C:\dev\ios\gob401_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'; P = r'C:\dev\ZoogiRollUnreal-p5style'
hb('start')
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
if os.path.exists(r'C:\dev\ios\b401_scripts.txt'):
    for sc in open(r'C:\dev\ios\b401_scripts.txt').read().split():
        with open(r'C:\dev\ios\%s_run.log' % sc[:-3], 'w') as lf:
            rc = subprocess.run('"%s\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "%s\\ZoogiRoll.uproject" -run=pythonscript -script="C:\\dev\\ios\\%s" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput' % (UE, P, sc), shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
        hb('%s rc %d' % (sc, rc))
    os.remove(r'C:\dev\ios\b401_scripts.txt')
subprocess.run([py, r"C:\dev\ios\p5run.py", open(r'C:\dev\ios\b401_tests.txt').read().strip()])
hb('tests done')
