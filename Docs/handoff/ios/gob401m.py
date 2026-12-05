# Nov 29 (Claude): B401 models - fetch Evan's 3 Tripo exports, bake the Vex + titan marbles, reduce the stone giant
import subprocess, glob, os, time
py = r"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
D = r'C:\dev\art\tripo401'; O = os.path.join(D, 'bake')
H = os.path.join(D, 'job_hb.txt')
def hb(s): open(H, 'a').write(time.strftime('%H:%M:%S ') + s + '\n')
hb('start')
if not os.path.exists(os.path.join(D, 'titan_tripo.glb')): subprocess.run([py, r'C:\dev\ios\dl_chars.py', D])
hb('dl done ' + ' '.join('%s=%d' % (os.path.basename(f), os.path.getsize(f)) for f in glob.glob(os.path.join(D, '*.glb'))))
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
log = open(os.path.join(O, 'bake_run.log'), 'w')
for k in ['vex', 'titan']:
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_marble_bake.py', '--', os.path.join(D, k + '_tripo.glb'), O, k], stdout=log, stderr=subprocess.STDOUT).returncode
    hb('bake %s rc %d' % (k, rc))
os.makedirs(r'C:\dev\assets_in\courttitan_lo', exist_ok=True)
with open(os.path.join(O, 'giant_run.log'), 'w') as lf:
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_stoneface_bake.py', '--', os.path.join(D, 'giant_tripo.glb'), r'C:\dev\assets_in\courttitan_lo\court_titan.glb'], stdout=lf, stderr=subprocess.STDOUT).returncode
hb('giant rc %d' % rc); hb('ALLDONE')
