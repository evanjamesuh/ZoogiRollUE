# Nov 29 (Claude): bake the 4 Tripo marbles (Blender headless)
import subprocess, glob, os, time
bl = sorted(glob.glob(r'C:\Program Files\Blender Foundation\Blender*\blender.exe'))
D = r'C:\dev\art\tripo'; O = os.path.join(D, 'bake')
log = open(os.path.join(O, 'bake_run.log'), 'w')
for k in ['frosti', 'bolt', 'pinpoint', 'nightshade']:
    t = time.time()
    rc = subprocess.run([bl[-1], '-b', '--python', r'C:\dev\ios\blend_marble_bake.py', '--', os.path.join(D, k + '_tripo.glb'), O, k], stdout=log, stderr=subprocess.STDOUT).returncode
    log.write('\n=== %s rc %d %.0fs\n' % (k, rc, time.time() - t)); log.flush()
log.write('ALLDONE\n'); log.close()
