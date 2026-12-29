# drive.py PORT MODE : acts in the Chrome page over DevTools on the same timeline as the RutaWave scripts.
# Modes: browse, pause; open and play only look at the page after the measurement, so as not to weigh on it.
# The last line starts with "ok" when the page is in the state that was to be measured.
import sys,json,socket,base64,os,time,urllib.request
port,mode=int(sys.argv[1]),sys.argv[2]; start=time.time()
def at(t): time.sleep(max(0,start+t-time.time()))
if mode in ('open','play'): at(50)
page=None
for _ in range(60):
    try:
        page=next(t for t in json.load(urllib.request.urlopen(f'http://127.0.0.1:{port}/json',timeout=1)) if t['type']=='page' and 'music.youtube' in t['url']); break
    except Exception: time.sleep(.25)
path=page['webSocketDebuggerUrl'].split(str(port),1)[1]
s=socket.create_connection(('127.0.0.1',port),timeout=10)
s.sendall(f'GET {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nSec-WebSocket-Version: 13\r\n\r\n'.encode())
f=s.makefile('rb')
while f.readline() not in (b'\r\n',b''): pass
n=0
def js(code):
    global n; n+=1
    b=json.dumps({'id':n,'method':'Runtime.evaluate','params':{'expression':code,'returnByValue':True}}).encode(); L=len(b)
    head=bytes([0x81])+(bytes([128|L]) if L<126 else bytes([254])+L.to_bytes(2,'big'))
    s.sendall(head+b'\0\0\0\0'+b)
    while True:
        h=f.read(2); L=h[1]&127
        if L==126: L=int.from_bytes(f.read(2),'big')
        elif L==127: L=int.from_bytes(f.read(8),'big')
        m=json.loads(f.read(L))
        if m.get('id')==n: return m.get('result',{}).get('result',{}).get('value')
state="(()=>{const v=document.querySelector('video');return location.pathname+location.search.slice(0,30)+' paused='+(v&&v.paused)+' t='+(v&&Math.round(v.currentTime))})()"
nav=lambda e:"document.querySelector('ytmusic-app').dispatchEvent(new CustomEvent('yt-navigate',{bubbles:true,composed:true,detail:{endpoint:%s}}))"%json.dumps(e)
if mode=='browse':
    b=lambda i:{'browseEndpoint':{'browseId':i}}; q=lambda t:{'searchEndpoint':{'query':t}}
    for i,e in enumerate([b('FEmusic_explore'),b('FEmusic_charts'),q('queen'),q('океан'),b('FEmusic_home'),q('rock'),b('FEmusic_explore'),q('jazz')]):
        at(4+i*3); js(nav(e)); time.sleep(1.5); print('nav',i,js(state),flush=True)
elif mode=='pause':
    at(12); print('before',js(state)); js("document.querySelector('video').pause()")
at(50)
shown=js("document.querySelectorAll('ytmusic-app ytmusic-responsive-list-item-renderer, ytmusic-app ytmusic-two-row-item-renderer, ytmusic-app ytmusic-player-queue-item').length") or 0
paused=js("document.querySelector('video')?.paused ?? null"); moving=js("document.querySelector('video')?.currentTime ?? 0") or 0
good=shown>0 and {'open':True,'pause':paused is True and moving>0}.get(mode, paused is False and moving>0)
print('ok' if good else 'NOT LOADED',shown,js(state))
