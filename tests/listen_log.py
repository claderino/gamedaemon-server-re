#!/usr/bin/env python3
"""Accept connections on a local port and log all received bytes (fake peer)."""
import socket, sys, threading, time
port = int(sys.argv[1]); log_path = sys.argv[2]
log = open(log_path, 'a', buffering=1)
def serve(c):
    try:
        while True:
            d = c.recv(65536)
            if not d: break
            log.write('%s RX %s\n' % (time.strftime('%H:%M:%S'), d.hex()))
    except Exception as e:
        log.write('%s END %s\n' % (time.strftime('%H:%M:%S'), e))
srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(('127.0.0.1', port)); srv.listen(8)
log.write('listener %d\n' % port)
while True:
    c, addr = srv.accept()
    log.write('%s ACCEPT %s\n' % (time.strftime('%H:%M:%S'), addr))
    threading.Thread(target=serve, args=(c,), daemon=True).start()
