# GameDaemon wire findings (from `decomp/unknown.c`)

## Command table

A 16-byte-stride handler table lives at dumped-image RVA `0xb2bad0`:

| slot | handler RVA | function | meaning |
|---|---|---|---|
| 0 | 0x28e310 | `FUN_7ff78b34e310` | game client hello (`GamePacketHandler.cpp`) |
| 1 | 0x28e720 | `FUN_7ff78b34e720` | mobile hello (`GamePacketHandler.cpp`) |
| 4 | 0x18710 | `FUN_7ff78b0d8710` | shared handler |
| 6 | 0x28eeb0 | `FUN_7ff78b34eeb0` | game handler |

Slots are `1 + 3*k`, as in the sibling LobbyDaemon tables.

## Game client hello (`sub_28E310`)

Decompose format `"hhqsqb"`:

```
u16 version        (must be 0x409)
u16 publisher-code (1, or 2..8; garena uses 7/8)
u64 magic          (must be 0xf320190f0403)
u16 char-count + UTF-16 publisher name
u64 extra-version  (must be 0x40000000000 for publishers 2..8)
u16 byte-count + auth bytes
```

Failure records (original file/line):

* `GamePacketHandler.cpp,0x94` `Session(%I64x), decompose hello packet fail`
* `0x9b` `Invalid version %d.%I64d ( Current %d.%I64d)`
* `0xa4` / `0xbb` `Invalid publisher code %s (ServerSide %s)`
* `0xb4` `Invalid extra version %I64d ( Current %I64d)`
* `0xc9` `Hello, Session(%I64X), Invalid auth data`
* `0xd8` `[game packet handler], Hello fail: SetHandshakeParameter fail`

The reconstruction implements frames 1/4 and the validation records
(`GameDaemon/src/Game/GameDaemon.cpp::HandleGameHello`).

## Handshake ciphers — RECOVERED

* RSA private key blob at dumped RVA `0x591aa0`: 4-byte bit count `0x80`,
  128-byte little-endian modulus, 4-byte bit count `0x80`, 128-byte
  little-endian private exponent. Verified self-consistent for `e=65537`
  (`pow(pow(m,e,n),d,n) == m`). Extracted by `analysis/gen_rsa_blob.py`.
* `HandshakePacketCrypt` (`FUN_7ff78b606200`) holds `RsaPublic`, `RsaPrivate`
  and `Blowfish` (`Blowfish::vftable`); its 0x18 vtable slot decrypts the
  client's RSA key into a 64-byte buffer, which seeds Blowfish.
* Blowfish is the standard algorithm with canonical pi constants — confirmed
  by the object layout (`P[18]` at +0x14, `S[1024]` at +0x5c, object size
  0x1060) and by `Blowfish::vftable` in the decompilation.
* Implemented in `src/Game/Crypto.{h,cpp}` with a self-contained 1024-bit
  Montgomery-free modular exponentiation and Blowfish key schedule. Run:

```
GameDaemon.exe --crypt-test
pow(3,5,7)=5
RSA+Blowfish self-test PASS
```

  The self-test decrypts a 128-byte ciphertext produced independently with
  PyCryptodome/Python big integers and checks that the recovered 64-byte key
  equals `00 01 02 ... 3f`, then round-trips an 8-byte Blowfish block.

## Encrypted frame layout — derived by oracle spy

`analysis/oracle_frame.cpp` maps the unpacked image as a DLL
(`analysis/make_oracle_dll.py`) and supplies fake crypt/send vtables to the
**original** encryption function `FUN_7ff78b5f24d0` (RVA `0x5324d0`). Output:

```
base 00007FFAFA2D0000
calling original encrypt/send path
ENCRYPT len=8 data=0200090004000102
SEND outlen=4002 size=10 mode=... buf=00000a00020009000400
```

This proves:

* the cipher encrypts the **fields** (command + body) in place at buffer+0x22;
* the length given to the cipher is `size - 2` (8 for a 10-byte packet);
* the send manager receives a pointer 2 bytes before the size word
  (`buffer+0x1e`) — the wire frame is `[u16 enc-code][u16 size][encrypted fields]`;
* the cipher's out-parameter byte (`mode`) is passed as the 5th send argument.

The same harness technique can now call any of the 14,669 recovered functions
directly by RVA, so the remaining ack plaintext can be recovered without a
real client capture.

## Remaining wire gap

`FUN_7ff78b5f24d0` encrypts every outgoing packet buffer and logs
`PacketBuffer.cpp,0x3c7: cannot ecrypt packet`; the compose format at RVA
`0x709780` is `"hb"`. The exact encrypted framing of the hello ack (where the
size word is replaced by the encrypted length and the command is inside the
encrypted region) has not been matched byte-for-byte yet. The key derivation
is solved; the remaining work is the frame/CBC details and a captured
plaintext ack.

## Mobile hello (`sub_28E720`)

Format `"hhsChh;"`: version 0x409, then a repeated block of
`(u16 property-id, u16 version)` pairs validated against the typed property
versions (CreatureProperty 0xf3, WeaponProperty 0x20, CostumeProperty 0x19,
GroceryProperty 0xf, QuestProperty 9, QuestList 8, EffectProperty 4,
RecycleTimeProperty 3, GemProperty 0x10, DiscoveryArea 2,
ActivatedTeleport 2, ClientOption 4, AccessoryProperty 0xc, ...).
