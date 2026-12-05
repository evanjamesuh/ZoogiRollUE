# Nov 24 (Claude): download Buzzy marble SFX (list C:\dev\proofs\sfx_marble\dl_list.txt "name url")
import urllib.request, os, time
D = r'C:\dev\proofs\sfx_marble'
L = open(os.path.join(D, 'dl_log.txt'), 'a')
def log(s): L.write(time.strftime('%H:%M:%S ') + s + '\n'); L.flush()
log('start')
for ln in open(os.path.join(D, 'dl_list.txt')):
    p = ln.split()
    if len(p) != 2: continue
    out = os.path.join(D, p[0] + '.mp3')
    if os.path.exists(out) and os.path.getsize(out) > 1000: continue
    try:
        req = urllib.request.Request(p[1], headers={'User-Agent': 'Mozilla/5.0'})
        data = urllib.request.urlopen(req, timeout=120).read()
        open(out + '.part', 'wb').write(data); os.replace(out + '.part', out); log('OK %s %d' % (p[0], len(data)))
    except Exception as e: log('FAIL %s %r' % (p[0], e))
log('done')
