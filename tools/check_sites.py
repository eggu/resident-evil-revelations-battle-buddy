"""Check that every patch site in src/battle_buddy.c still holds the expected rerev.exe bytes."""
import struct
import sys

BASE = 0x400000
SITES = {
    0x631b38: bytes.fromhex('f30f109e1c100000'),  # movss xmm3, [esi+0x101c] (door mNpcNearRange)
    0x112a584: struct.pack('<f', 275.0),
    0x112a58c: struct.pack('<f', 375.0),
    0x112a590: struct.pack('<f', 500.0),
    0x6368ff: bytes.fromhex('f30f118e1c100000'),  # door ctor stores the 180 default
    0xff66cc: struct.pack('<f', 180.0),
    0x6ccddc: bytes.fromhex('f30f108384000000'),  # movss xmm0, [ebx+0x84] (partner hit damage rate)
}
LEVEL_FLOAT, LEVEL_INT = 0x8c7a60, 0x8c7940
FLOAT_CALLS = [0x614ffa, 0x615031, 0x615055, 0x615079, 0x61509d, 0x61514a, 0x615181, 0x6151a5, 0x6151c9,
               0x6151ed, 0x615a17, 0x615d90, 0x61bdb3, 0x61ede7, 0x61ee9f, 0x61ef43, 0x61f00a, 0x61f2ba]
KILL_CALLS = [0x566697, 0x57a4cf, 0x6cd085, 0x89a3ec]  # record kill (src/raid_kills.c)
for site in KILL_CALLS:
    SITES[site] = b'\xe8' + struct.pack('<i', 0x89eca0 - site - 5)
SITES[0x6cd02f] = b'\x0f\x85' + struct.pack('<i', 0x6cd101 - 0x6cd02f - 6)  # death: AI partner kill skipped (src/raid_kills.c)
AIM_CALLS = [0x610ebd, 0x61107d]
for site in (0x61960f, 0x619673):  # target drop check, virtual call (src/target.c)
    SITES[site] = b'\x8b\x42\x48\xff\xd0'
for slot in (0x102c6f8, 0x102ce00, 0x102d178, 0x102d960, 0x102db50, 0x102ddf8):  # combat move vtable slot (src/target.c)
    SITES[slot] = struct.pack('<I', 0x610740)
for site in (0x61be70, 0x61c3b6):  # propose target (src/target.c)
    SITES[site] = b'\xe8' + struct.pack('<i', 0x617a10 - site - 5)
for site in AIM_CALLS:
    SITES[site] = b'\xe8' + struct.pack('<i', 0x610600 - site - 5)
INT_CALLS = [0x614eb2, 0x614ee4, 0x614f04, 0x614f24, 0x614f44]
SITES[0x6103bf] = b'\x74\x6f'                          # melee: no-player jump, made unconditional (src/melee.c)
SITES[0x610265] = b'\x3d' + struct.pack('<I', 0x80020000)  # melee: NPC-class compare, 0x80020001 when on
# Firing-function calls Partner Raid Mode redirects and Battle Buddy takes back to the game function (src/skill.c).
PRM_CALLS = {0x6159b7: 0x614e30, 0x615d30: 0x614e30, 0x61bd53: 0x614e30, 0x61ed87: 0x614e30, 0x61ee3f: 0x614e30,
             0x61eee3: 0x614e30, 0x61efab: 0x614e30, 0x61f25b: 0x614e30, 0x615c68: 0x614f70, 0x615c5a: 0x6150c0}
for site, target in PRM_CALLS.items():
    SITES[site] = b'\xe8' + struct.pack('<i', target - site - 5)
for site in FLOAT_CALLS + INT_CALLS:
    target = LEVEL_FLOAT if site in FLOAT_CALLS else LEVEL_INT
    SITES[site] = b'\xe8' + struct.pack('<i', target - site - 5)
for va, value in zip([0x112a848, 0x112a84c, 0x112a850, 0x112a858, 0x112a87c, 0x112a8b4, 0x112a8b8, 0x112a8bc,
                      0x112a3c8, 0x112a3cc, 0x112a3d0, 0x112a3d4, 0x112a4d4, 0x112a4d8],
                     [0.5, 0.5, 0.3, 1.0, 1.0, 1.0, 2.0, 4.0, 500.0, 1000.0, 1200.0, 1.0, 1000.0, 700.0]):
    SITES[va] = struct.pack('<f', value)


def mapped(exe: bytes, va: int, size: int) -> bytes:
    pe = struct.unpack_from('<I', exe, 0x3c)[0]
    count = struct.unpack_from('<H', exe, pe + 6)[0]
    table = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
    for i in range(count):
        vsize, vaddr, rsize, raw = struct.unpack_from('<IIII', exe, table + 40 * i + 8)
        if vaddr <= va - BASE < vaddr + max(vsize, rsize):
            off = raw + va - BASE - vaddr
            return exe[off:off + size]
    raise ValueError(f'{va:#x} not mapped')


# Partner Raid Mode (rev1_raid_bot 1.1.0, dinput8.dll SHA-256 a1d8f14b...3606) patches these ranges itself.
# Battle Buddy takes back the eight reaction calls and ten firing calls (PRM_CALLS) and rewrites the enemy search
# ranges 0x112a3c8/0x112a3cc (DetectNear/DetectFar) every frame, so the Raid partner's behaviour is its own (src/skill.c).
PARTNER_BOT = {0x42b82a: 2, 0x42a849: 2, 0x42c2ba: 5, 0x42b0cc: 5, 0x578f7d: 1, 0x5c9529: 6, 0x6c6a51: 5, 0x5c95e0: 5,
               0x615c68: 5, 0x615c5a: 5, 0x6c984e: 5, 0x6b8aa9: 5, 0x6cd487: 5, 0x880b98: 2, 0x880c06: 2, 0x4255d7: 3,
               0x880b9e: 6, 0x614f55: 2, 0x61508e: 2, 0x6151de: 2, 0x1064f48: 4, 0x112a3c8: 8}
for site in (0x615a17, 0x615d90, 0x61bdb3, 0x61ede7, 0x61ee9f, 0x61ef43, 0x61f00a, 0x61f2ba,   # reaction
             0x6159b7, 0x615d30, 0x61bd53, 0x61ed87, 0x61ee3f, 0x61eee3, 0x61efab, 0x61f25b,   # shots per burst
             0x4d1f08, 0x512bd3, 0x561df5, 0x561e7e, 0x59a8f3, 0x59bc4d):                     # grabs
    PARTNER_BOT[site] = 5
SHARED_WITH_PARTNER_BOT = {0x615a17, 0x615d90, 0x61bdb3, 0x61ede7, 0x61ee9f, 0x61ef43, 0x61f00a, 0x61f2ba, 0x112a3c8, 0x112a3cc,
                           *PRM_CALLS}


def main() -> None:
    exe = open(sys.argv[1], 'rb').read()
    bad = [f'{va:#x}' for va, want in SITES.items() if mapped(exe, va, len(want)) != want]
    assert not bad, 'unexpected bytes at ' + ', '.join(bad)
    shared = {va for va, want in SITES.items()
              for bot, size in PARTNER_BOT.items() if va < bot + size and bot < va + len(want)}
    assert shared == SHARED_WITH_PARTNER_BOT, f'new overlap with Partner Raid Mode: {sorted(map(hex, shared ^ SHARED_WITH_PARTNER_BOT))}'
    print(f'{len(SITES)} patch sites match; {len(shared)} shared with Partner Raid Mode (taken back)')


main()
