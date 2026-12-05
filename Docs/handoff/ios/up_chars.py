# Nov 28 (Claude): upload Evan's Bolt / Frosti reference sheets to Buzzy presigned URLs (the Linux VM proxy blocks R2)
import urllib.request, os
B = 'https://buzzy-prod.77f536c8dbc81728dc85e6d5b763c674.r2.cloudflarestorage.com/file-service'
Q = 'X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=86bc58d12144abf8e0c7bb7ea5b4ccc3%2F20261129%2Fauto%2Fs3%2Faws4_request&X-Amz-Date=20261129T044435Z&X-Amz-Expires=3600&X-Amz-SignedHeaders=content-length%3Bhost%3Bif-none-match&x-id=PutObject&X-Amz-Signature='
D = r'C:\dev\proofs\chars395'
J = [('bolt_wrap.png','ee7fa5a4-a9f6-4212-97ad-8a828f254759','2fcdd8b4ae8787e96bb5fbc42f0c2f98bfcdb63b26c1a90ea2a28013204dca99'),
     ('blue_wrap.png','c82258f7-0e61-4cf0-bd63-3f43ce17c6aa','c038aa5e758d2fbec0b9acb7554be811484f3ade650494d2bbdb3d6b60104c84'),
     ('both_faces.png','c3aa09e6-3a49-4cc3-a474-180fcd9934cf','048baceae21c6de0568c387fdafcd87dffa92c91d7207aa863a876d485ca4b77'),
     ('blue_face.png','73594c51-ae42-496b-af4e-94ed00fbd5bb','3c66a9997bd9e8aef4768b273b8fb6175519991a4d3a2a1053041db6024bdf2a')]
out = []
for f, k, s in J:
    data = open(os.path.join(D, f), 'rb').read()
    r = urllib.request.Request(B + '/' + k + '.png?' + Q + s, data=data, method='PUT', headers={'If-None-Match': '*', 'Content-Type': 'image/png', 'Content-Length': str(len(data))})
    try:
        with urllib.request.urlopen(r, timeout=120) as resp: out.append('%s %d' % (f, resp.status))
    except Exception as e: out.append('%s ERR %s' % (f, e))
open(os.path.join(D, 'upload_result.txt'), 'w').write('\n'.join(out))
