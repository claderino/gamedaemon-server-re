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

## Handshake encryption blocker

On success the original builds the reply through `FUN_7ff78b5f24d0` which
encrypts every packet buffer in the chain and logs
`PacketBuffer.cpp,0x3c7: PacketBuffer, cannot ecrypt packet, error-code:%d`.
The compose format at dumped RVA `0x709780` is `"hb"`. The cipher/key schedule
is in the packed `.bns0` stub and is not reproduced; therefore the exact
encrypted hello ack cannot yet be emitted byte-for-byte. This is the single
largest remaining gap for gameplay wire equivalence and is documented as such.

## Mobile hello (`sub_28E720`)

Format `"hhsChh;"`: version 0x409, then a repeated block of
`(u16 property-id, u16 version)` pairs validated against the typed property
versions (CreatureProperty 0xf3, WeaponProperty 0x20, CostumeProperty 0x19,
GroceryProperty 0xf, QuestProperty 9, QuestList 8, EffectProperty 4,
RecycleTimeProperty 3, GemProperty 0x10, DiscoveryArea 2,
ActivatedTeleport 2, ClientOption 4, AccessoryProperty 0xc, ...).
