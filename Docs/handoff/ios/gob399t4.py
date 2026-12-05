# Nov 29 (Claude): B399 - force colour compression on the face textures, then the Frosti expression test
import subprocess, os, time
try: os.close(os.open(r'C:\dev\ios\b399t4.excl', os.O_CREAT | os.O_EXCL | os.O_WRONLY))
except FileExistsError: raise SystemExit
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'; P = r'C:\dev\ZoogiRollUnreal-p5style'
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
with open(r'C:\dev\ios\fix_ballfaces_run.log', 'w') as lf:
    subprocess.run('"%s\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "%s\\ZoogiRoll.uproject" -run=pythonscript -script="C:\\dev\\ios\\fix_ballfaces.py" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput' % (UE, P), shell=True, stdout=lf, stderr=subprocess.STDOUT)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b399_expr"])
