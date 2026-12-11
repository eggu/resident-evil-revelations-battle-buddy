// Raid: kills by the AI partner (Partner Raid Mode bot) count as the player's. Two game rules stand in the way:
// the death handler never records an AI partner's kill (below), and the kill recorder 0x89eca0 stores every kill, but raises the player's kill count (+0x758) only when the killer's
// player index (+0xe2c) is the local player's, so the bot's kills never reach "all enemies killed".
// While the recorder runs, the bot borrows the local player's index; it gets its own back right after.
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define RECORD_KILL 0x89eca0u // (class, enemy index, killer index, enemy, hit, flag), ret 0x18
#define UNIT_CLASS 0x6c9e10u
#define PLAYERS 0x11e0510u
#define LOCAL_INDEX 0x882d60u
#define PLAYER_UNIT 0x882670u
static const uintptr_t kill_sites[] = {0x566697, 0x57a4cf, 0x6cd085, 0x89a3ec};

typedef char(THISCALL *record_fn)(void *, uint32_t, int, int, void *, BYTE *, int);

static BOOL is_player_class(BYTE *unit)
{
    return unit && (((uint32_t(THISCALL *)(BYTE *))UNIT_CLASS)(unit) & 0xf00f0000u) == 0x80010000u;
}

// Same killer pick as the recorder: hit +0x40, else +0x44. Only an AI player (+0xe30 == 2) in Raid mode qualifies,
// so online Raid partners and the campaign are left alone.
static BYTE *raid_bot_killer(BYTE *hit)
{
    if (!hit || !in_raid_mode())
        return NULL;
    BYTE *killer = *(BYTE **)(hit + 0x40);
    if (!is_player_class(killer))
        killer = *(BYTE **)(hit + 0x44);
    return is_player_class(killer) && *(int *)(killer + 0xe30) == 2 ? killer : NULL;
}

static char THISCALL record_kill(void *stats, uint32_t type, int index, int killer_index, void *enemy, BYTE *hit, int flag)
{
    record_fn original = (record_fn)RECORD_KILL;
    BYTE *bot = raid_bot_killer(hit);
    void *players = *(void **)PLAYERS;
    BYTE *local = bot && players ? ((BYTE * (THISCALL *)(void *, int)) PLAYER_UNIT)(
                                       players, ((int(THISCALL *)(void *))LOCAL_INDEX)(players))
                                 : NULL;
    if (!local || local == bot)
        return original(stats, type, index, killer_index, enemy, hit, flag);
    int own = *(int *)(bot + 0xe2c);
    *(int *)(bot + 0xe2c) = *(int *)(local + 0xe2c);
    char result = original(stats, type, index, killer_index, enemy, hit, flag);
    *(int *)(bot + 0xe2c) = own;
    return result;
}

// The enemy death handler 0x6ccf30 also skips the recorder outright when the killer is an AI partner
// (0x6a7c20: class 0x8002 or +0xe30 == 2), which covers the Raid bot. Its last skip branch (0x6cd02f, edi = hit,
// esi = enemy) is sent to the record path 0x6cd035 instead when the hit names the Raid bot.
int __cdecl record_bot_death(BYTE *hit)
{
    return raid_bot_killer(hit) != NULL;
}

__attribute__((naked)) static void unrecorded_stub(void)
{
    __asm__("pushal\n\t"
            "push %edi\n\t"
            "call _record_bot_death\n\t"
            "add $4, %esp\n\t"
            "test %eax, %eax\n\t"
            "popal\n\t"
            "jz 1f\n\t"
            "push $0x6cd035\n\t"
            "ret\n"
            "1:\n\t"
            "push $0x6cd101\n\t"
            "ret\n\t");
}

static BOOL redirect_skip(void)
{
    const uintptr_t site = 0x6cd02f; // jne 0x6cd101 (killer is not a weapon-trap class)
    BYTE expected[6] = {0x0f, 0x85}, patched[6] = {0x0f, 0x85};
    int32_t from = (int32_t)(0x6cd101 - (site + 6)), to = (int32_t)((uintptr_t)unrecorded_stub - (site + 6));
    for (int b = 0; b < 4; ++b)
        expected[2 + b] = (BYTE)(from >> (8 * b)), patched[2 + b] = (BYTE)(to >> (8 * b));
    return patch_bytes(site, expected, patched, sizeof patched);
}

BOOL install_raid_kills(void)
{
    BOOL applied = redirect_skip();
    for (unsigned i = 0; i < sizeof kill_sites / sizeof *kill_sites; ++i) {
        BYTE expected[5] = {0xe8}, patched[5] = {0xe8};
        int32_t from = (int32_t)(RECORD_KILL - (kill_sites[i] + 5)), to = (int32_t)((uintptr_t)record_kill - (kill_sites[i] + 5));
        for (int b = 0; b < 4; ++b)
            expected[1 + b] = (BYTE)(from >> (8 * b)), patched[1 + b] = (BYTE)(to >> (8 * b));
        applied &= patch_bytes(kill_sites[i], expected, patched, sizeof patched);
    }
    return applied;
}
