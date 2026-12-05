# Nov 22 b349 (Claude): downloads the Buzzy coach VO (SourceArt/Audio/VO_Coach/urls.txt) to <name>.mp3
import urllib.request, os, time
D = r'C:\dev\ZoogiRollUnreal-p5style\SourceArt\Audio\VO_Coach'
log = open(os.path.join(D, 'dl_log.txt'), 'w')
n = 0
for ln in open(os.path.join(D, 'urls.txt')):
    p = ln.split()
    if len(p) != 2: continue
    try:
        req = urllib.request.Request(p[1], headers={'User-Agent': 'Mozilla/5.0'})
        b = urllib.request.urlopen(req, timeout=60).read()
        open(os.path.join(D, p[0] + '.mp3'), 'wb').write(b); n += 1
        log.write('%s %d\n' % (p[0], len(b)))
    except Exception as e: log.write('%s FAIL %s\n' % (p[0], e))
log.write('DONE %d\n' % n); log.close()
