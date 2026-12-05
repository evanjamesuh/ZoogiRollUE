# Nov 23 (Claude): PUT the Ch6 reference stills to Buzzy's presigned URLs (log: proofs\story_clips\refs6\up_log.txt)
import urllib.request, os
D = r'C:\dev\proofs\story_clips\refs6'
U = {
 'team.jpg': 'https://buzzy-prod.77f536c8dbc81728dc85e6d5b763c674.r2.cloudflarestorage.com/file-service/e89290b1-7ae5-41b7-b223-aaac9cb1ae1e.jpg?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=86bc58d12144abf8e0c7bb7ea5b4ccc3%2F20261124%2Fauto%2Fs3%2Faws4_request&X-Amz-Date=20261124T010208Z&X-Amz-Expires=3600&X-Amz-SignedHeaders=content-length%3Bhost%3Bif-none-match&x-id=PutObject&X-Amz-Signature=3175564376747dd3b6550afab1c4498458b6f0ffc1462b27a4018fc12265768a',
 'bolt.jpg': 'https://buzzy-prod.77f536c8dbc81728dc85e6d5b763c674.r2.cloudflarestorage.com/file-service/837a9587-4bba-452f-a57d-c263f33ef5e4.jpg?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=86bc58d12144abf8e0c7bb7ea5b4ccc3%2F20261124%2Fauto%2Fs3%2Faws4_request&X-Amz-Date=20261124T010208Z&X-Amz-Expires=3600&X-Amz-SignedHeaders=content-length%3Bhost%3Bif-none-match&x-id=PutObject&X-Amz-Signature=9a4bb3d0def51aef41987207f7826a638b91edda4e950debb5fae6387e7179a6',
 'shadow.jpg': 'https://buzzy-prod.77f536c8dbc81728dc85e6d5b763c674.r2.cloudflarestorage.com/file-service/26917807-025a-41e6-9961-2c281eadbc42.jpg?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=86bc58d12144abf8e0c7bb7ea5b4ccc3%2F20261124%2Fauto%2Fs3%2Faws4_request&X-Amz-Date=20261124T010208Z&X-Amz-Expires=3600&X-Amz-SignedHeaders=content-length%3Bhost%3Bif-none-match&x-id=PutObject&X-Amz-Signature=34635fb5f67cb98b5b70d7d52292ad378e2a5756e8179e72cad9b3736f349baf',
 'darkbolt.jpg': 'https://buzzy-prod.77f536c8dbc81728dc85e6d5b763c674.r2.cloudflarestorage.com/file-service/3280aa32-7964-4390-8bbb-cabedacb7f83.jpg?X-Amz-Algorithm=AWS4-HMAC-SHA256&X-Amz-Credential=86bc58d12144abf8e0c7bb7ea5b4ccc3%2F20261124%2Fauto%2Fs3%2Faws4_request&X-Amz-Date=20261124T010208Z&X-Amz-Expires=3600&X-Amz-SignedHeaders=content-length%3Bhost%3Bif-none-match&x-id=PutObject&X-Amz-Signature=8f30adba80ffd06743f06c81be06e252022232e7815dff2a0a4a1516b5fd1b98',
}
L = open(os.path.join(D, 'up_log.txt'), 'w')
for f, u in U.items():
    b = open(os.path.join(D, f), 'rb').read()
    try:
        r = urllib.request.urlopen(urllib.request.Request(u, data=b, method='PUT', headers={'If-None-Match': '*', 'Content-Type': 'image/jpeg', 'Content-Length': str(len(b))}), timeout=60)
        L.write('%s %d\n' % (f, r.status))
    except Exception as e: L.write('%s FAIL %r\n' % (f, e))
L.write('DONE\n'); L.close()
