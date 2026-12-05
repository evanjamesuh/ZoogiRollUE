# Nov 15 (Claude): download finished Buzzy story clips (list: C:\dev\proofs\story_clips\grok_list.txt "name url") into story_clips\new
import urllib.request, os, time
D = r'C:\dev\proofs\story_clips'
L = open(os.path.join(D, 'grok_log.txt'), 'a')
def log(s): L.write(time.strftime('%H:%M:%S ') + s + '\n'); L.flush()
log('start')
for ln in open(os.path.join(D, 'grok_list.txt')):
    p = ln.split()
    if len(p) != 2: continue
    out = os.path.join(D, 'grok', p[0] + '.mp4')
    if os.path.exists(out) and os.path.getsize(out) > 100000: continue
    try:
        req = urllib.request.Request(p[1], headers={'User-Agent': 'Mozilla/5.0'})
        data = urllib.request.urlopen(req, timeout=120).read()
        open(out + '.part', 'wb').write(data); os.replace(out + '.part', out); log('OK %s %d' % (p[0], len(data)))
    except Exception as e: log('FAIL %s %r' % (p[0], e))
log('done')
