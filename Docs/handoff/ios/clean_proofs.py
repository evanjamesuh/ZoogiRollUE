# Dec 5 (Claude, Evan "Clear space"): delete C:\dev\proofs\p5_style test-run folders older than 3 days (frames/screens only; previews elsewhere stay)
import os, shutil, time
R = r'C:\dev\proofs\p5_style'; cut = time.time() - 3 * 86400; out = r'C:\dev\ios\clean_proofs.txt'
def size(p):
    t = 0
    for r, ds, fs in os.walk(p):
        for f in fs:
            try: t += os.lstat(os.path.join(r, f)).st_size
            except OSError: pass
    return t
tot = 0; n = 0
with open(out, 'w') as f:
    f.write('START %s\n' % time.strftime('%H:%M:%S')); f.flush()
    for d in sorted(os.listdir(R)):
        p = os.path.join(R, d)
        if not os.path.isdir(p) or os.path.getmtime(p) > cut: continue
        s = size(p); shutil.rmtree(p, ignore_errors=True); tot += s; n += 1
        if n % 25 == 0: f.write('%d folders, %.1f GB\n' % (n, tot / 2**30)); f.flush()
    f.write('DONE %d folders, %.1f GB freed %s\n' % (n, tot / 2**30, time.strftime('%H:%M:%S')))
