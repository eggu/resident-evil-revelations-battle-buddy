// Partner ammo. The AI partner fires and reloads like the player, from its own bag (owner +0xfe8). Nothing fills
// a Raid bot's bag, so once its magazines are empty it stops shooting. The weapon picker (0x60f7a0) only takes a
// gun slot (0-2) that 0x5c51e0 says still has ammo, loaded or in the bag.
// bb.ammo: a gun with neither gets a full magazine (+0xf7c loaded rounds, 0x5fa660 magazine size).
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define AMMO_LEFT 0x5c51e0u // (pack, slot, with_bag) -> rounds; 999 for unlimited weapons
#define MAGAZINE 0x5fa660u  // (weapon) -> magazine size

typedef BYTE *(THISCALL *SlotItem)(BYTE *, int);
typedef unsigned (THISCALL *SlotId)(BYTE *, int);

void refill_ammo(const BYTE *manager)
{
    if (!bb.ammo)
        return;
    BYTE *pack = *(BYTE *const *)(*(const BYTE *const *)(manager + 0x68) + 0xfe8);
    if (!pack)
        return;
    void *const *vt = *(void *const *const *)pack;
    for (int slot = 0; slot < 3; ++slot) {
        BYTE *weapon = ((SlotItem)vt[0x14 / 4])(pack, slot);
        if (!weapon || (((SlotId)vt[0x58 / 4])(pack, slot) & 0xf00f0000u) != 0x80050000u ||
            ((int (THISCALL *)(BYTE *, int, int))AMMO_LEFT)(pack, slot, 1) > 0)
            continue;
        int size = ((int (THISCALL *)(BYTE *))MAGAZINE)(weapon);
        if (size <= 0)
            continue;
        *(int *)(weapon + 0xf7c) = size;
        if (bb.log) {
            char line[64];
            wsprintfA(line, "%lu,ammo_refill,%d,%d\r\n", GetTickCount(), slot, size);
            log_text(line);
        }
    }
}
