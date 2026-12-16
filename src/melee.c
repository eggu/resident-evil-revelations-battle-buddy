// Partner melee. The combat move (0x610740) picks melee (state 5) when 0x610230 says so: the partner is not an NPC
// class (0x8002xxxx, so the campaign partner never melees), the target is an enemy (0x8003xxxx, not 0x80031440/42)
// whose vtable +0x1c4 says it can be meleed (staggered), it is within [0x112a4e0] 300 cm in front, the player is
// farther from it than the partner and more than [0x112a4e4] 400 cm away, and the line is clear. The enemy then
// reserves the partner (+0x15c8, 0x56d180) and hands it the melee request (0x6a8060: +0x1340/+0x1344).
// The game never moves the partner in for it, so it only happened when an enemy staggered next to it.
// bb.melee: run to a staggered target (A), drop the player-distance rules (B) and let the campaign partner melee (C).
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define CLASS_OF 0x6c9e10u        // (object) -> DTI class id
#define SET_DESTINATION 0x60c4c0u // (think, vec4): the combat move's destination
static const float rush_range = 800.0f, reach = 250.0f; // cm; the game melees within 300

// B: `je 0x610430` (no player) becomes `jmp`, skipping both player-distance tests. C: the NPC-class compare
// `cmp eax, 0x80020000` (after `and 0xf00f0000`) becomes 0x80020001, which never matches. One byte each, so the
// render thread can flip them while the game thread runs the code.
static const BYTE player_rule = 0x74, player_skip = 0xeb, npc_rule = 0x00, npc_skip = 0x01;

void apply_melee(void)
{
    // ponytail: one of each pair fails when the bytes are already in place, which is the state we want.
    patch_bytes(0x6103bf, bb.melee ? &player_rule : &player_skip, bb.melee ? &player_skip : &player_rule, 1);
    patch_bytes(0x610266, bb.melee ? &npc_rule : &npc_skip, bb.melee ? &npc_skip : &npc_rule, 1);
}

BOOL install_melee(void)
{
    BOOL clean = *(const BYTE *)0x6103bf == player_rule && *(const BYTE *)0x610266 == npc_rule;
    if (clean)
        apply_melee();
    log_text("tick_ms,melee_rush|melee_state,distance_cm,actor_e30,melee_request\r\n");
    return clean;
}

static BOOL meleeable(const BYTE *enemy)
{
    unsigned id = ((unsigned (THISCALL *)(const BYTE *))CLASS_OF)(enemy);
    if ((id & 0xf00f0000u) != 0x80030000u || id == 0x80031440u || id == 0x80031442u)
        return FALSE;
    struct { unsigned char ok; float radius; } out = {0, 0.0f};
    ((void (THISCALL *)(const BYTE *, void *))(*(void *const *const *)enemy)[0x1c4 / 4])(enemy, &out);
    return out.ok;
}

static void log_once(const char *event, const BYTE *self, const BYTE *enemy, const BYTE **last)
{
    if (!bb.log || *last == enemy)
        return;
    *last = enemy;
    const float *at = (const float *)(self + 0xe0), *to = (const float *)(enemy + 0xe0);
    float dx = to[0] - at[0], dy = to[1] - at[1], dz = to[2] - at[2];
    char line[96];
    // +0xe30 1 player / 2 AI; +0x1344 the melee request the enemy hands over (0x6a8060)
    wsprintfA(line, "%lu,%s,%d,%d,%d\r\n", GetTickCount(), event, (int)__builtin_sqrtf(dx * dx + dy * dy + dz * dz),
              *(const int *)(self + 0xe30), *(const int *)(self + 0x1344));
    log_text(line);
}

// Logs when the game's own test picked melee (state 5): the test passed; whether it lands is up to the character.
void melee_seen(BYTE *think)
{
    static const BYTE *last;
    const BYTE *manager = *(const BYTE *const *)(think + 4);
    const BYTE *enemy = *(const BYTE *const *)(manager + 0x7c);
    if (enemy && *(const int *)(think + 0x44) == 5)
        log_once("melee_state", *(const BYTE *const *)(manager + 0x68), enemy, &last);
}

// A: from the combat move hook, after the game's pick. Stand (0) and approach (4) only, like the reposition move.
BOOL melee_rush(BYTE *think, int *mode)
{
    static const BYTE *logged;
    const BYTE *manager = *(const BYTE *const *)(think + 4);
    const BYTE *self = *(const BYTE *const *)(manager + 0x68), *enemy = *(const BYTE *const *)(manager + 0x7c);
    int *state = (int *)(think + 0x44);
    if (!bb.melee || !enemy || (*state != 0 && *state != 4) || !meleeable(enemy))
        return FALSE;
    const float *at = (const float *)(self + 0xe0), *to = (const float *)(enemy + 0xe0);
    float dx = to[0] - at[0], dy = to[1] - at[1], dz = to[2] - at[2], d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < reach * reach || d2 > rush_range * rush_range)
        return FALSE;
    float destination[4] __attribute__((aligned(16))) = {to[0], to[1], to[2], 0};
    ((void (THISCALL *)(BYTE *, float *))SET_DESTINATION)(think, destination);
    *state = 4;
    *mode = 2; // run: the partner faces the enemy as it arrives, which the melee test needs
    log_once("melee_rush", self, enemy, &logged);
    return TRUE;
}
