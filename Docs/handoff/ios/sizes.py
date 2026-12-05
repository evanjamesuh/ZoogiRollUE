import os, time
out = r'C:\dev\ios\sizes.txt'
def size(p):
    t = 0
    for r, ds, fs in os.walk(p, onerror=lambda e: None):
        for f in fs:
            try: t += os.lstat(os.path.join(r, f)).st_size
            except OSError: pass
    return t
roots = [r'C:\dev', r'C:\Users\skybi', r'C:\Users\skybi\AppData\Local', r'C:\Users\skybi\Videos', r'C:\Users\skybi\Downloads', r'C:\dev\ZoogiRollUnreal-p5style', r'C:\dev\proofs', r'C:\dev\ZoogiRollUnreal-p5style\Saved']
with open(out, 'w') as f:
    f.write('START %s\n' % time.strftime('%H:%M:%S')); f.flush()
    for R in roots:
        try: names = os.listdir(R)
        except OSError: continue
        res = []
        for n in names:
            p = os.path.join(R, n)
            if os.path.islink(p): continue
            try: s = size(p) if os.path.isdir(p) else os.path.getsize(p)
            except OSError: continue
            res.append((s, p))
        res.sort(reverse=True)
        for s, p in res[:25]:
            if s > 300 * 2**20: f.write('%7.1f GB  %s\n' % (s / 2**30, p))
        f.write('--\n'); f.flush()
    f.write('DONE %s\n' % time.strftime('%H:%M:%S'))
