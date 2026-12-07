// Raid partner weapons without touching any saved inventory.
// The partner's bag is built by 0x5c8cc0. In offline Raid its non-local slot asks the game's Raid loadout table
// for weapons 1-3 (0x5c95e0 -> 0x6f4550) and creates a new weapon instance from the answer; we only change that
// answer. Parts are applied to the new instance (0x5fa8e0 copies them into weapon +0x1284) from our own copy of
// the player's item, read from the Raid save without writing to it.
#include "common.h"
#include "raid_pick.h"

#define THISCALL __attribute__((thiscall))
#define LOADOUT_LOOKUP 0x6f4550u // thiscall(table, key, slot 1-3) -> weapon id
#define APPLY_PARTS 0x5fa8e0u    // thiscall(weapon, parts*)
#define RAID_SAVE 0x116a7dcu     // Raid save data (vtable 0x108e678)
#define FIND_INVENTORY 0x84b170u // thiscall(save, key) -> inventory: +0x1c count, +0x28 items
#define SHARED_INVENTORY 0x80011000u // Raid weapons of the player (all characters), see 0x859140

typedef struct {
    uint32_t vtable; // 0x1018640
    BYTE data[0x3c];
} Parts;

static Parts parts[3];
static int parts_ready[3];
static int read_int(uintptr_t a) { return *(volatile int *)a; }

// The player's equipped Raid weapons 1-3 (ids and parts) straight from the save, read only.
static void player_weapons(uint32_t ids[3], const BYTE *items[3])
{
    for (int i = 0; i < 3; ++i)
        ids[i] = 0x80000000u, items[i] = NULL;
    BYTE *save = *(BYTE **)RAID_SAVE;
    if (!save || *(uint32_t *)save != 0x108e678u)
        return;
    const BYTE *inventory = ((const BYTE *(THISCALL *)(void *, uint32_t))FIND_INVENTORY)(save, SHARED_INVENTORY);
    if (!inventory)
        return;
    uint32_t count = *(const uint32_t *)(inventory + 0x1c);
    const BYTE *const *list = *(const BYTE *const *const *)(inventory + 0x28);
    for (uint32_t i = 0; i < 3 && i < count && list; ++i) {
        const BYTE *item = list[i];
        // Weapon item (vtable 0x108e454): +4 id, +0x18 parts block (vtable 0x1018640, returned by its slot 6).
        if (item && *(const uint32_t *)item == 0x108e454u && *(const uint32_t *)(item + 0x18) == 0x1018640u)
            ids[i] = *(const uint32_t *)(item + 4), items[i] = item;
    }
}

static void note(const char *what, int slot, uint32_t value)
{
    if (!bb.log)
        return;
    char line[96];
    wsprintfA(line, "%lu,raid,%s,%d,%08lx\r\n", GetTickCount(), what, slot, (unsigned long)value);
    log_text(line);
}

void raid_gear_reset(void)
{
    for (int i = 0; i < 3; ++i)
        parts_ready[i] = 0;
}

// Replaces `call 0x6f4550` at 0x5c95e0: reached only for the non-local slot of an offline Raid without a session.
static uint32_t THISCALL loadout_lookup(void *table, uint32_t key, int slot)
{
    uint32_t game = ((uint32_t(THISCALL *)(void *, uint32_t, int))LOADOUT_LOOKUP)(table, key, slot);
    if (slot < 1 || slot > 3 || !raid_stage_live())
        return game;
    int index = slot - 1, from;
    uint32_t ids[3];
    const BYTE *items[3];
    player_weapons(ids, items);
    uint32_t id = raid_pick_weapon(raid.weapon[index], ids, game, &from);
    parts_ready[index] = from >= 0 && raid.weapon_parts;
    if (parts_ready[index]) {
        const BYTE *block = items[from] + 0x18;
        parts[index].vtable = 0x1018640u;
        for (int i = 0; i < 0x3c; ++i)
            parts[index].data[i] = block[4 + i];
    }
    note("weapon", slot, id);
    return id;
}

// Called from parts_stub for each new weapon of a partner slot (esi = weapon, slot, bag).
void __cdecl partner_parts(void *weapon, int slot, const BYTE *bag)
{
    if (slot < 0 || slot > 2 || !weapon || !parts_ready[slot] || !raid_stage_live())
        return;
    const BYTE *owner = bag ? *(const BYTE *const *)(bag + 0xd0) : NULL;
    if (!owner || read_int((uintptr_t)owner + 0xe30) != 2)
        return;
    Parts copy = parts[slot]; // 0x5fa8e0 copies from it; it never keeps the pointer
    ((void(THISCALL *)(void *, Parts *))APPLY_PARTS)(weapon, &copy);
    note("weapon_parts", slot + 1, *(const uint32_t *)(parts[slot].data + 0xc));
}

// Replaces `cmp dword [esp+0x1c],0 / je 0x5c9c8e` at 0x5c9ad7 (after the slot's weapon instance went into the bag).
// [esp+0x1c] is the saved item the player path reads parts from; it is 0 for the partner path.
__attribute__((naked)) static void parts_stub(void)
{
    __asm__(
        "cmpl $0, 0x1c(%esp)\n\t"
        "je 1f\n\t"
        "push $0x5c9ae2\n\t"
        "ret\n"
        "1:\n\t"
        "pushal\n\t"
        "pushl 0x34(%esp)\n\t" // bag   (caller [esp+0x14])
        "pushl 0x34(%esp)\n\t" // slot  (caller [esp+0x10])
        "push %esi\n\t"        // new weapon instance
        "call _partner_parts\n\t"
        "add $12, %esp\n\t"
        "popal\n\t"
        "push $0x5c9c8e\n\t"
        "ret\n\t");
}

// Firing class: the AI tables (0x614e30 shots, 0x614f70 interval, 0x6150c0 pause) skip weapons without a class
// (rocket launcher). For our partner only, such a weapon uses the magnum entries, as in the reference mod.
int __cdecl rocket_policy(const BYTE *manager, uint32_t weapon_class)
{
    const BYTE *owner = manager ? *(const BYTE *const *)(manager + 0x68) : NULL;
    return raid_rocket_policy(raid_stage_live(), owner ? read_int((uintptr_t)owner + 0xe30) : 0, weapon_class);
}

#define ROCKET_STUB(name, known, match, magnum, skip)                                                                \
    __attribute__((naked)) static void name(void)                                                                    \
    {                                                                                                                  \
        __asm__("cmp $" #known ", %eax\n\t"                                                                            \
                "je 2f\n\t"                                                                                            \
                "pushal\n\t"                                                                                           \
                "sub $64, %esp\n\t"                                                                                    \
                "movups %xmm0, (%esp)\n\t"                                                                             \
                "movups %xmm1, 16(%esp)\n\t"                                                                           \
                "movups %xmm2, 32(%esp)\n\t"                                                                           \
                "movups %xmm3, 48(%esp)\n\t"                                                                           \
                "push %eax\n\t"                                                                                        \
                "push %esi\n\t"                                                                                        \
                "call _rocket_policy\n\t"                                                                              \
                "add $8, %esp\n\t"                                                                                     \
                "movups (%esp), %xmm0\n\t"                                                                             \
                "movups 16(%esp), %xmm1\n\t"                                                                           \
                "movups 32(%esp), %xmm2\n\t"                                                                           \
                "movups 48(%esp), %xmm3\n\t"                                                                           \
                "add $64, %esp\n\t"                                                                                    \
                "test %eax, %eax\n\t"                                                                                  \
                "popal\n\t"                                                                                            \
                "jne 1f\n\t"                                                                                           \
                "push $" #skip "\n\t"                                                                                  \
                "ret\n"                                                                                                \
                "1:\n\t"                                                                                               \
                "push $" #magnum "\n\t"                                                                                \
                "ret\n"                                                                                                \
                "2:\n\t"                                                                                               \
                "push $" #match "\n\t"                                                                                 \
                "ret\n\t");                                                                                            \
    }
// 0x614f50 cmp eax,0x80050d00 / jne 0x614f5c: 0x0d00 keeps 9999 shots (0x614f57), unknown -> magnum (0x614f37).
ROCKET_STUB(rocket_shots_stub, 0x80050d00, 0x614f57, 0x614f37, 0x614f5c)
// 0x615089 / 0x6151d9 cmp eax,0x80050100 / jne: magnum entries follow at +7.
ROCKET_STUB(rocket_interval_stub, 0x80050100, 0x615090, 0x615090, 0x6150ad)
ROCKET_STUB(rocket_pause_stub, 0x80050100, 0x6151e0, 0x6151e0, 0x6151fd)

typedef struct {
    uintptr_t site;
    BYTE original[11];
    int size;
    const void *target;
    BYTE opcode;
} Patch;

static BOOL matches(const Patch *p)
{
    for (int i = 0; i < p->size; ++i)
        if (((const BYTE *)p->site)[i] != p->original[i])
            return FALSE;
    return TRUE;
}

static BOOL apply(const Patch *p)
{
    BYTE code[11];
    int32_t displacement = (int32_t)((uintptr_t)p->target - (p->site + 5));
    code[0] = p->opcode;
    for (int i = 0; i < 4; ++i)
        code[1 + i] = (BYTE)(displacement >> (8 * i));
    for (int i = 5; i < p->size; ++i)
        code[i] = 0x90;
    return patch_bytes(p->site, p->original, code, p->size);
}

// Weapons and parts go together (all three sites or none); the firing-class stubs are a second group.
static BOOL install_group(const Patch *patches, int count)
{
    for (int i = 0; i < count; ++i)
        if (!matches(&patches[i]))
            return FALSE;
    for (int i = 0; i < count; ++i)
        if (!apply(&patches[i])) {
            for (int k = 0; k < i; ++k) {
                BYTE now[11];
                for (int b = 0; b < patches[k].size; ++b)
                    now[b] = ((const BYTE *)patches[k].site)[b];
                patch_bytes(patches[k].site, now, patches[k].original, patches[k].size);
            }
            return FALSE;
        }
    return TRUE;
}

void install_raid_gear(void)
{
    const Patch weapons[] = {
        {0x5c95e0, {0xe8, 0x6b, 0xaf, 0x12, 0x00}, 5, (const void *)loadout_lookup, 0xe8},
        {0x5c9ad7, {0x83, 0x7c, 0x24, 0x1c, 0x00, 0x0f, 0x84, 0xac, 0x01, 0x00, 0x00}, 11, (const void *)parts_stub, 0xe9},
    };
    const Patch rocket[] = {
        {0x614f50, {0x3d, 0x00, 0x0d, 0x05, 0x80, 0x75, 0x05}, 7, (const void *)rocket_shots_stub, 0xe9},
        {0x615089, {0x3d, 0x00, 0x01, 0x05, 0x80, 0x75, 0x1d}, 7, (const void *)rocket_interval_stub, 0xe9},
        {0x6151d9, {0x3d, 0x00, 0x01, 0x05, 0x80, 0x75, 0x1d}, 7, (const void *)rocket_pause_stub, 0xe9},
    };
    raid_gear_reset();
    log_text(install_group(weapons, 2) ? "Raid partner weapons hooked.\r\n" : "Raid partner weapons patch conflict.\r\n");
    log_text(install_group(rocket, 3) ? "Raid partner firing classes hooked.\r\n" : "Raid partner firing class patch conflict.\r\n");
}
