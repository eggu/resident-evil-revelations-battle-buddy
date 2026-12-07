// Head aim: the partner's aim and line-of-fire point comes from 0x610600 (target vtable +0xc8, a fixed body joint,
// lowered 25 cm beyond 1.2 m). With HeadAim on, it is moved to the target's head joint when one can be found.
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define AIM_POINT 0x610600u // cNpcThinkCombat aim point (this = think, out vec4) -> out
static const uintptr_t aim_sites[] = {0x610ebd /* aim target, Combat slot 40 */, 0x61107d /* line of fire, slot 42 */};

// Revelations units: joint id -> index map at +0x2b8, 0xa0-byte joints at +0x2b4 with the world position at +0x40,
// unit origin at +0x40 (as the native aim getter 0x5882b0 reads them). Units are cm.
static const float head_low = 100, head_high = 230, head_axis = 40;

// ponytail: highest joint near the vertical axis at standing head height (RE5 Battle Buddy rule); bent-over or
// non-humanoid skeletons fall back to the game's point.
static BOOL find_head(const BYTE *unit, float out[3])
{
    const BYTE *map = *(const BYTE *const *)(unit + 0x2b8), *joints = *(const BYTE *const *)(unit + 0x2b4);
    if (!map || !joints)
        return FALSE;
    const float *origin = (const float *)(unit + 0x40);
    const float *best = NULL;
    for (int id = 0; id < 0x100; ++id) {
        if (map[id] == 0xff)
            continue;
        const float *p = (const float *)(joints + map[id] * 0xa0 + 0x40);
        float up = p[1] - origin[1], dx = p[0] - origin[0], dz = p[2] - origin[2];
        if (up >= head_low && up <= head_high && dx * dx + dz * dz <= head_axis * head_axis && (!best || p[1] > best[1]))
            best = p;
    }
    if (!best)
        return FALSE;
    out[0] = best[0], out[1] = best[1], out[2] = best[2];
    return TRUE;
}

static float *THISCALL aim_point(BYTE *think, float *out)
{
    ((float *(THISCALL *)(BYTE *, float *))AIM_POINT)(think, out);
    const BYTE *manager = *(const BYTE **)(think + 4);
    const BYTE *target = manager ? *(const BYTE *const *)(manager + 0x7c) : NULL;
    if (bb.head_aim && target)
        find_head(target, out);
    return out;
}

BOOL install_aim(void)
{
    BOOL applied = TRUE;
    for (unsigned i = 0; i < sizeof aim_sites / sizeof *aim_sites; ++i) {
        BYTE expected[5] = {0xe8}, patched[5] = {0xe8};
        int32_t from = (int32_t)(AIM_POINT - (aim_sites[i] + 5)), to = (int32_t)((uintptr_t)aim_point - (aim_sites[i] + 5));
        for (int b = 0; b < 4; ++b)
            expected[1 + b] = (BYTE)(from >> (8 * b)), patched[1 + b] = (BYTE)(to >> (8 * b));
        applied &= patch_bytes(aim_sites[i], expected, patched, sizeof patched);
    }
    return applied;
}
