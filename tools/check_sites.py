"""Check that every patch site in src/battle_buddy.c still holds the expected rerev.exe bytes."""
import struct
import sys
from pathlib import Path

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
AIM_CALLS = [0x610ebd, 0x61107d]
for site in AIM_CALLS:
    SITES[site] = b'\xe8' + struct.pack('<i', 0x610600 - site - 5)
INT_CALLS = [0x614eb2, 0x614ee4, 0x614f04, 0x614f24, 0x614f44]
for site in FLOAT_CALLS + INT_CALLS:
    target = LEVEL_FLOAT if site in FLOAT_CALLS else LEVEL_INT
    SITES[site] = b'\xe8' + struct.pack('<i', target - site - 5)
# Raid partner (src/raid.c): slot-2 class branches and the load/create calls in aEpisodeBase.
SITES[0x42b823] = bytes.fromhex('83b9f400000000742b')  # cmp [ecx+0xf4],0 / je 0x42b857
SITES[0x42a842] = bytes.fromhex('83b8f400000000742c')  # cmp [eax+0xf4],0 / je 0x42a877
SITES[0x42c2ba] = b'\xe8' + struct.pack('<i', 0x42b720 - 0x42c2ba - 5)
SITES[0x42b0cc] = b'\xe8' + struct.pack('<i', 0x42a730 - 0x42b0cc - 5)
# Raid features (src/raid_care.c): calls hooked and bytes toggled only in a live Raid partner stage.
for site, target in [(0x6c984e, 0x49c3b0), (0x6b8aa9, 0x5c4050), (0x6cd487, 0x899bb0)] + \
        [(s, 0x578f30) for s in (0x4d1f08, 0x512bd3, 0x561df5, 0x561e7e, 0x59a8f3, 0x59bc4d)]:
    SITES[site] = b'\xe8' + struct.pack('<i', target - site - 5)
SITES[0x578f7d] = bytes.fromhex('74')            # enemy targeting skips AI characters
SITES[0x880b98] = bytes.fromhex('7455')          # partner voice: offline duo lines
SITES[0x880c06] = bytes.fromhex('7450')
SITES[0x4255d7] = bytes.fromhex('0f94c1')
SITES[0x880b9e] = bytes.fromhex('39b7f8000000')
SITES[0x112a3c8] = struct.pack('<2f', 500.0, 1000.0)  # enemy detection near/far (cm)
# Raid partner weapons (src/raid_gear.c): loadout answer, parts on the new weapon, firing classes.
SITES[0x5c95e0] = b'\xe8' + struct.pack('<i', 0x6f4550 - 0x5c95e0 - 5)
SITES[0x5c9ad7] = bytes.fromhex('837c241c000f84ac010000')  # cmp [esp+0x1c],0 / je 0x5c9c8e
SITES[0x614f50] = bytes.fromhex('3d000d05807505')          # cmp eax,0x80050d00 / jne 0x614f5c
SITES[0x615089] = bytes.fromhex('3d00010580751d')          # cmp eax,0x80050100 / jne 0x6150ad
SITES[0x6151d9] = bytes.fromhex('3d00010580751d')          # cmp eax,0x80050100 / jne 0x6151fd
# Raid screen detector (src/raid_screen.c): vtable slot 4 is `mov eax, DTI; ret` and every entry is in .text.
SCREENS = [(0x107f5a8, 0x1181624, 54), (0x10846b0, 0x11821f0, 62), (0x1084ac0, 0x1182254, 61), (0x1086ed8, 0x11824e4, 61),
           (0x10882b8, 0x1182514, 61), (0x1089340, 0x1182598, 61), (0x108a390, 0x118272c, 54), (0x108a788, 0x11827b4, 54),
           (0x10896c0, 0x118261c, 54)]
# Vtables the weapon copy checks before reading (Raid save, weapon item, parts block).
for va, value in [(0x108e678 + 0x4c, 0x859140), (0x108e454 + 0x18, 0x84d110)]:
    SITES[va] = struct.pack('<I', value)
for va, value in zip([0x112a848, 0x112a84c, 0x112a850, 0x112a858, 0x112a87c, 0x112a8b4, 0x112a8b8, 0x112a8bc],
                     [0.5, 0.5, 0.3, 1.0, 1.0, 1.0, 2.0, 4.0]):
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


def mapped_offset(exe: bytes, va: int) -> int:
    pe = struct.unpack_from('<I', exe, 0x3c)[0]
    table = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
    for i in range(struct.unpack_from('<H', exe, pe + 6)[0]):
        vsize, vaddr, rsize, raw = struct.unpack_from('<IIII', exe, table + 40 * i + 8)
        if vaddr <= va - BASE < vaddr + max(vsize, rsize):
            return raw + va - BASE - vaddr
    raise ValueError(f'{va:#x} not mapped')


def registered(exe: bytes, class_id: int) -> bool:
    push = b'\x68' + struct.pack('<I', class_id)
    i = exe.find(push)
    while i >= 0:
        window = exe[i:i + 48]
        for j in range(5, 40):
            if window[j] == 0xe8:
                # file offset -> VA is only needed for the call target; .text raw and virtual offsets differ by a constant
                delta = 0x401000 - mapped_offset(exe, 0x401000)
                if i + j + delta + 5 + struct.unpack_from('<i', window, j + 1)[0] == 0x8e1330:
                    return True
        i = exe.find(push, i + 1)
    return False


def main() -> None:
    exe = open(sys.argv[1], 'rb').read()
    bad = [f'{va:#x}' for va, want in SITES.items() if mapped(exe, va, len(want)) != want]
    assert not bad, 'unexpected bytes at ' + ', '.join(bad)
    for vtable, dti, entries in SCREENS:
        slots = struct.unpack(f'<{entries}I', mapped(exe, vtable, entries * 4))
        assert all(0x401000 <= s < 0xfbc27b for s in slots), f'screen vtable {vtable:#x} has entries outside .text'
        assert mapped(exe, slots[4], 6) == b'\xb8' + struct.pack('<I', dti) + b'\xc3', f'screen vtable {vtable:#x} DTI'
    # Raid partner classes in src/raid.c must be uPl classes this exe registers (push id ... call 0x8e1330).
    import re
    text = (Path(__file__).parent.parent / 'src' / 'raid.c').read_text(encoding='utf-8')
    table = text[text.index('raid_characters[RAID_CHARACTER_COUNT]'):text.index('raid_profiles')]
    classes = {int(v, 16) for v in re.findall(r'0x8001[0-9a-f]{4}', table)}
    missing = [f'{c:#x}' for c in sorted(classes) if not registered(exe, c)]
    assert len(classes) == 25 and not missing, f'unregistered Raid classes: {missing} ({len(classes)} found)'
    print(f'{len(SITES)} patch sites and {len(SCREENS)} screen vtables match')


main()
