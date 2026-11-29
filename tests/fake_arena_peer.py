#!/usr/bin/env python3
"""Minimal arena-lobby fake: accept the game hello and send the sibling-verified ack."""
import socket, sys, threading, time
port = int(sys.argv[1]); log_path = sys.argv[2]
log = open(log_path, 'a', buffering=1)
ACK = bytes.fromhex('090002000100000000')  # cmd 2, channel index 1
def serve(c):
    try:
        d = c.recv(65536)
        if d:
            log.write('%s RX %s\n' % (time.strftime('%H:%M:%S'), d.hex()))
            c.sendall(ACK)
            log.write('%s TX %s\n' % (time.strftime('%H:%M:%S'), ACK.hex()))
        while c.recv(65536):
            pass
    except Exception as e:
        log.write('%s END %s\n' % (time.strftime('%H:%M:%S'), e))
srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(('127.0.0.1', port)); srv.listen(8)
log.write('fake arena %d\n' % port)
while True:
    c, a = srv.accept(); threading.Thread(target=serve, args=(c,), daemon=True).start()
