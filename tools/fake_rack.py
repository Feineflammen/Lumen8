"""Simuliertes Rack zum Testen von Lumen ohne Hardware.
Liefert Lumen auf http://127.0.0.1:8080 aus (wie das Rack auf http://192.168.4.1), beantwortet /api/info
und nimmt auf Port 81 die WebSocket-Bilder entgegen (512 Bytes = Kanal 1–512). Zeigt jede Sekunde, was ankommt.
Aufruf: python3 tools/fake_rack.py app/lumen8.html      (Port 81 braucht unter Linux/macOS evtl. sudo)
Dann im Browser http://127.0.0.1:8080 öffnen."""
import asyncio, base64, hashlib, sys, json
HTML=open(sys.argv[1],'rb').read()
stats={'frames':0,'last':b''}
async def http(reader,writer):
    req=(await reader.readuntil(b'\r\n\r\n')).decode()
    path=req.split(' ')[1]
    if path.startswith('/api/info'):
        body=json.dumps({'lumen8rack':True,'version':6,'build':0,'latest':-1,'update':False,'updating':False,'mode':'ap','ip':'127.0.0.1'}).encode(); ct='application/json'
    else:
        body=HTML; ct='text/html; charset=utf-8'
    writer.write(f'HTTP/1.1 200 OK\r\nContent-Type: {ct}\r\nContent-Length: {len(body)}\r\nConnection: close\r\n\r\n'.encode()+body)
    await writer.drain(); writer.close()
async def ws(reader,writer):
    req=(await reader.readuntil(b'\r\n\r\n')).decode()
    key=[l.split(':',1)[1].strip() for l in req.split('\r\n') if l.lower().startswith('sec-websocket-key')][0]
    acc=base64.b64encode(hashlib.sha1((key+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()).decode()
    writer.write(f'HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {acc}\r\n\r\n'.encode()); await writer.drain()
    try:
        while True:
            h=await reader.readexactly(2); op=h[0]&15; n=h[1]&127
            if n==126: n=int.from_bytes(await reader.readexactly(2),'big')
            elif n==127: n=int.from_bytes(await reader.readexactly(8),'big')
            mask=await reader.readexactly(4); data=bytearray(await reader.readexactly(n))
            for i in range(n): data[i]^=mask[i%4]
            if op==8: break
            if op==2: stats['frames']+=1; stats['last']=bytes(data)
    except Exception as e: pass
    writer.close()
async def report():
    while True:
        await asyncio.sleep(1); print('WS frames', stats['frames'], 'len', len(stats['last']), 'ch1-8', list(stats['last'][:8]), flush=True)
async def main():
    await asyncio.start_server(http,'127.0.0.1',8080); await asyncio.start_server(ws,'127.0.0.1',81)
    await report()
asyncio.run(main())
