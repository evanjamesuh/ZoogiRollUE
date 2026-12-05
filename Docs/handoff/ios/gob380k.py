# Nov 26 (Claude): B379 - decimate the stone face in Blender, re-import it, boulder test
import subprocess, os, time, glob
H = r'C:\dev\ios\gob120_hb.txt'
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + '380k ' + s + '\n')
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
UE = r'C:\Program Files\Epic Games\UE_5.6'
P = r'C:\dev\ZoogiRollUnreal-p5style'
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
hb('blender: %s' % bl)
if not bl: raise SystemExit
src = r'C:\dev\assets_in\stoneface\stone_face.glb'; dst = r'C:\dev\assets_in\stoneface_lo\stone_face.glb'
os.makedirs(os.path.dirname(dst), exist_ok=True)
with open(r'C:\dev\ios\blend_stoneface_run.log', 'w') as lf:
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_stoneface_bake.py', '--', src, dst], stdout=lf, stderr=subprocess.STDOUT).returncode
hb('blender rc %d, out %s' % (rc, os.path.getsize(dst) if os.path.exists(dst) else -1))
if not os.path.exists(dst): raise SystemExit
subprocess.run('taskkill /IM UnrealEditor.exe /F', shell=True); time.sleep(5)
import shutil
old = r'C:\dev\ZoogiRollUnreal-p5style\Content\Story\Boulder'
if os.path.isdir(old):
    os.makedirs(r'C:\dev\_to_delete', exist_ok=True); shutil.move(old, r'C:\dev\_to_delete\Boulder_old_' + time.strftime('%H%M%S')); hb('old Boulder assets moved to _to_delete')
with open(r'C:\dev\ios\import_stoneface_run.log', 'w') as lf:
    rc = subprocess.run('"%s\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "%s\\ZoogiRoll.uproject" -run=pythonscript -script="C:\\dev\\ios\\import_stoneface.py" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput' % (UE, P), shell=True, stdout=lf, stderr=subprocess.STDOUT).returncode
hb('import rc %d' % rc)
subprocess.run([py, r"C:\dev\ios\p5run.py", "b379_boulder,b380_golem,b380_map8"])
hb('shots: ' + open(r'C:\dev\ios\p5_status.txt').read().replace('\n', ' | ')[-160:])
