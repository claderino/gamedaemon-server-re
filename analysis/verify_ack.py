#!/usr/bin/env python3
"""Decrypt a captured reconstruction hello-ack with the recovered Blowfish key."""
from Crypto.Cipher import Blowfish
import struct, sys
reply = bytes.fromhex(sys.argv[1])
key = bytes(range(64))
size_word = struct.unpack_from('<H', reply)[0]
print('size word = %#06x  enc-code=%d payload_len=%d' % (size_word, size_word >> 12, (size_word & 0xfff) * 4))
cipher = Blowfish.new(key, Blowfish.MODE_ECB)
plain = cipher.decrypt(reply[2:])
print('plaintext =', plain[:70].hex())
assert plain[:6] == bytes.fromhex('020009004000')
assert plain[6:70] == key
print('ACK STRUCTURE PASS')
