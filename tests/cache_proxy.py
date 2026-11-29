#!/usr/bin/env python3
"""Log raw frames between our GameDaemon and the original CacheDaemon."""
import socket, threading, sys, time
LISTEN = int(sys.argv[1]); TARGET = int(sys.argv[2]); LOG = sys.argv[3]
log = open(LOG, 'a', buffering=1)
def pump(a, b, tag):
    try:
        while True:
            d = a.recv(65536)
            if not d: break
            log.write('%s %s %s\n' % (time.strftime('%H:%M:%S'), tag, d.hex()))
            b.sendall(d)
    except Exception as e:
        log.write('%s %s END %s\n' % (time.strftime('%H:%M:%S'), tag, e))
srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(('127.0.0.1', LISTEN)); srv.listen(5)
log.write('proxy %d -> %d\n' % (LISTEN, TARGET))
while True:
    c, _ = srv.accept()
    u = socket.create_connection(('127.0.0.1', TARGET))
    threading.Thread(target=pump, args=(c, u, 'C->S'), daemon=True).start()
    threading.Thread(target=pump, args=(u, c, 'S->C'), daemon=True).start()
