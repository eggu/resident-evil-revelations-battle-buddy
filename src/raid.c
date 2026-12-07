// Offline solo Raid partner: fills the game's own second character slot with an AI character.
// aEpisodeBase loads (0x42b720) and creates (0x42a730) both slots; with network PlayMode 0 the game
// leaves slot 2 empty. Only while our wrapper runs one of them for an offline solo Raid stage does
// the slot-2 branch take the partner class; every other call keeps the original branch.
#include "common.h"
#include <stdio.h>
#include "raid_pick.h"

#define THISCALL __attribute__((thiscall))
#define GAME_SYSTEM 0x1169108u  // [+0x24]+0x20: 0 campaign, 1 Raid
#define NET_SYSTEM 0x1169398u   // +0xf4 network::PlayMode (-1 none, 0 offline, 2 online), +0xb4/+0xbc[slot] level
#define SESSION_OWNER 0x11e0510u
#define SESSION_ACTIVE 0x881cf0u // thiscall bool: a network session exists
#define LOAD_FUNC 0x42b720u
#define CREATE_FUNC 0x42a730u
#define LOAD_CALL 0x42c2bau
#define CREATE_CALL 0x42b0ccu
#define LOAD_BRANCH 0x42b823u   // cmp [ecx+0xf4],0 / je 0x42b857
#define CREATE_BRANCH 0x42a842u // cmp [eax+0xf4],0 / je 0x42a877

// uPl< ... > classes registered in rerev.exe (DTI ids); costume sets as offered by the reference mod.
const RaidCharacter raid_characters[RAID_CHARACTER_COUNT] = {
    {"Jill", "질", {0x80011010, 0x80011110, 0x80011310}, 3, {"Default", "Episode 1-2", "Alternate"}, {"기본", "에피소드 1-2", "대체 의상"}},
    {"Chris", "크리스", {0x80011000, 0x80011100, 0x80011300}, 3, {"Default", "Cold weather", "Alternate"}, {"기본", "방한복", "대체 의상"}},
    {"Parker", "파커", {0x80011020, 0x80011120, 0x80011220}, 3, {"Default", "Episode 1-2", "Alternate"}, {"기본", "에피소드 1-2", "대체 의상"}},
    {"Keith", "키스", {0x80011040, 0x80011140, 0x80011240}, 3, {"Default", "Cold weather", "Alternate"}, {"기본", "방한복", "대체 의상"}},
    {"Jessica", "제시카", {0x80011030, 0x80011130, 0x80011230}, 3, {"Default", "Cold weather", "Alternate"}, {"기본", "방한복", "대체 의상"}},
    {"Quint", "퀸트", {0x80011050, 0x80011150}, 2, {"Default", "Cold weather"}, {"기본", "방한복"}},
    {"Raymond", "레이먼드", {0x80011070}, 1, {"Default"}, {"기본"}},
    {"O'Brien", "오브라이언", {0x80011060}, 1, {"Default"}, {"기본"}},
    {"Morgan", "모건", {0x80011080}, 1, {"Default"}, {"기본"}},
    {"Norman", "노먼", {0x80011090}, 1, {"Default"}, {"기본"}},
    {"Rachel", "레이철", {0x800110a0, 0x800115a0}, 2, {"Default", "Alternate"}, {"기본", "대체 의상"}},
    {"Hunk", "헝크", {0x800110b0, 0x800111a0}, 2, {"Default", "Alternate"}, {"기본", "대체 의상"}},
};
// Defensive, Normal, Aggressive, Maximum (reference mod table): burst, shot interval, burst pause, reaction.
const float raid_profiles[RAID_PROFILE_COUNT][RAID_COMBAT_COUNT] = {
    {0.75f, 1.25f, 1.5f, 1.5f}, {1.0f, 1.0f, 1.0f, 1.0f}, {2.0f, 0.5f, 0.3f, 0.3f}, {3.0f, 0.35f, 0.15f, 0.15f}};

RaidSettings raid = {0, 0, 0, 0, 1, 2, {2.0f, 0.5f, 0.3f, 0.3f}, 0, 0, 1, 1, 1, 1,
                     1, 35, 500, 3, 5, 1, 50, 1, 1, 350, 1.5f, 350, {0, 0, 0}, 1};

volatile int raid_slot;    // read by the branch stubs; set only inside the wrappers below
static uint32_t raid_class = 0x80011010;
static BOOL load_latched, class_fixed; // class_fixed: chosen for the stage now loading
static volatile LONG stage_partner;

static int read_int(uintptr_t address) { return *(volatile int *)address; }

static BOOL offline_solo_raid(void)
{
    uintptr_t game = (uintptr_t)read_int(GAME_SYSTEM), net = (uintptr_t)read_int(NET_SYSTEM);
    uintptr_t session = (uintptr_t)read_int(SESSION_OWNER);
    if (!game || !net || !session)
        return FALSE;
    uintptr_t mode = (uintptr_t)read_int(game + 0x24);
    return mode && read_int(mode + 0x20) == 1 && read_int(net + 0xf4) == 0 &&
           !((unsigned char(THISCALL *)(void *))SESSION_ACTIVE)((void *)session); // returns al only
}

BOOL raid_stage_live(void) { return stage_partner && offline_solo_raid(); }

BOOL raid_offline_solo(void) { return offline_solo_raid(); }

const float *raid_combat(void) { return raid_stage_live() ? raid.combat : NULL; }

// ---- Settings ----
static int clamp_int(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

void load_raid(const WCHAR *ini)
{
    RaidSettings r = raid;
    WCHAR v[32];
#define FLAG(key, field) r.field = read_value(ini, L"Raid", key, v) ? v[0] == L'1' : r.field
#define INT(key, field, lo, hi) r.field = (int)decimal_setting(ini, L"Raid", key, (float)r.field, lo, hi)
#define NUM(key, field, lo, hi) r.field = decimal_setting(ini, L"Raid", key, r.field, lo, hi)
    FLAG(L"Partner", enabled);
    INT(L"Character", character, 0, RAID_CHARACTER_COUNT - 1);
    INT(L"Costume", costume, 0, 2);
    FLAG(L"FixedLevel", fixed_level);
    INT(L"Level", level, 1, 50);
    INT(L"Profile", profile, 0, RAID_PROFILE_COUNT);
    if (r.profile < RAID_PROFILE_COUNT)
        for (int i = 0; i < RAID_COMBAT_COUNT; ++i)
            r.combat[i] = raid_profiles[r.profile][i];
    NUM(L"Burst", combat[RAID_BURST], 0.25f, 5.0f);
    NUM(L"ShotInterval", combat[RAID_SHOT], 0.1f, 3.0f);
    NUM(L"BurstPause", combat[RAID_PAUSE], 0.1f, 3.0f);
    NUM(L"Reaction", combat[RAID_REACTION], 0.1f, 3.0f);
    NUM(L"DetectNear", detect_near, 0.0f, 5000.0f);
    NUM(L"DetectFar", detect_far, 0.0f, 10000.0f);
    FLAG(L"EnemiesTarget", targetable);
    FLAG(L"Voice", voice);
    FLAG(L"AutoEscape", auto_escape);
    FLAG(L"IgnoreDamage", ignore_damage);
    FLAG(L"Heal", heal);
    INT(L"HealAt", heal_at, 5, 95);
    INT(L"HealAmount", heal_amount, 50, 5000);
    INT(L"HealItems", heal_items, 0, 99);
    INT(L"HealCooldown", heal_cooldown, 1, 120);
    FLAG(L"Revive", revive);
    INT(L"ReviveHealth", revive_health, 10, 100);
    NUM(L"ReviveRange", revive_range, 100.0f, 2000.0f);
    FLAG(L"ReviveButton", revive_button);
    NUM(L"ReviveHold", revive_hold, 0.5f, 5.0f);
    FLAG(L"ShareHeal", share_heal);
    NUM(L"ShareRange", share_range, 100.0f, 2000.0f);
    INT(L"Weapon1", weapon[0], 0, RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT - 1);
    INT(L"Weapon2", weapon[1], 0, RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT - 1);
    INT(L"Weapon3", weapon[2], 0, RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT - 1);
    FLAG(L"WeaponParts", weapon_parts);
#undef FLAG
#undef INT
#undef NUM
    r.costume = clamp_int(r.costume, 0, raid_characters[r.character].costumes - 1);
    raid = r;
}

static void put(const WCHAR *ini, const WCHAR *key, float value, const WCHAR *format)
{
    WCHAR text[32];
    swprintf(text, 32, format, value);
    WritePrivateProfileStringW(L"Raid", key, text, ini);
}

void save_raid(const WCHAR *ini)
{
    const RaidSettings r = raid;
    const WCHAR *i = L"%.0f", *f = L"%.2f";
    put(ini, L"Partner", (float)r.enabled, i);
    put(ini, L"Character", (float)r.character, i);
    put(ini, L"Costume", (float)r.costume, i);
    put(ini, L"FixedLevel", (float)r.fixed_level, i);
    put(ini, L"Level", (float)r.level, i);
    put(ini, L"Profile", (float)r.profile, i);
    put(ini, L"Burst", r.combat[RAID_BURST], f);
    put(ini, L"ShotInterval", r.combat[RAID_SHOT], f);
    put(ini, L"BurstPause", r.combat[RAID_PAUSE], f);
    put(ini, L"Reaction", r.combat[RAID_REACTION], f);
    put(ini, L"DetectNear", r.detect_near, i);
    put(ini, L"DetectFar", r.detect_far, i);
    put(ini, L"EnemiesTarget", (float)r.targetable, i);
    put(ini, L"Voice", (float)r.voice, i);
    put(ini, L"AutoEscape", (float)r.auto_escape, i);
    put(ini, L"IgnoreDamage", (float)r.ignore_damage, i);
    put(ini, L"Heal", (float)r.heal, i);
    put(ini, L"HealAt", (float)r.heal_at, i);
    put(ini, L"HealAmount", (float)r.heal_amount, i);
    put(ini, L"HealItems", (float)r.heal_items, i);
    put(ini, L"HealCooldown", (float)r.heal_cooldown, i);
    put(ini, L"Revive", (float)r.revive, i);
    put(ini, L"ReviveHealth", (float)r.revive_health, i);
    put(ini, L"ReviveRange", r.revive_range, i);
    put(ini, L"ReviveButton", (float)r.revive_button, i);
    put(ini, L"ReviveHold", r.revive_hold, L"%.1f");
    put(ini, L"ShareHeal", (float)r.share_heal, i);
    put(ini, L"ShareRange", r.share_range, i);
    put(ini, L"Weapon1", (float)r.weapon[0], i);
    put(ini, L"Weapon2", (float)r.weapon[1], i);
    put(ini, L"Weapon3", (float)r.weapon[2], i);
    put(ini, L"WeaponParts", (float)r.weapon_parts, i);
}

// ---- Spawn ----
static void log_event(const char *step, BOOL partner, BOOL always)
{
    static int last_load = -1;
    if (!bb.log || (!always && partner == last_load))
        return;
    if (!always)
        last_load = partner;
    uintptr_t game = (uintptr_t)read_int(GAME_SYSTEM), net = (uintptr_t)read_int(NET_SYSTEM);
    uintptr_t mode = game ? (uintptr_t)read_int(game + 0x24) : 0;
    char line[128];
    wsprintfA(line, "%lu,raid,%s,%s,mode=%d,play_mode=%d,class=%08lx\r\n", GetTickCount(), step,
              partner ? "partner" : "original", mode ? read_int(mode + 0x20) : -9, net ? read_int(net + 0xf4) : -9,
              (unsigned long)raid_class);
    log_text(line);
}

// The load step may be polled every frame while a stage loads; the class is fixed at the first poll of a load.
static unsigned THISCALL load_wrapper(void *episode)
{
    BOOL partner = raid.enabled && offline_solo_raid();
    if (partner && !class_fixed) {
        const RaidCharacter *c = &raid_characters[clamp_int(raid.character, 0, RAID_CHARACTER_COUNT - 1)];
        raid_class = c->classes[clamp_int(raid.costume, 0, c->costumes - 1)];
        class_fixed = TRUE;
        raid_stage_loading(TRUE);
    }
    load_latched = partner;
    log_event("load", partner, FALSE);
    if (!partner && InterlockedExchange(&stage_partner, 0))
        raid_stage_loading(FALSE);
    raid_slot = partner;
    unsigned result = ((unsigned(THISCALL *)(void *))LOAD_FUNC)(episode);
    raid_slot = 0;
    return result;
}

static unsigned THISCALL create_wrapper(void *episode)
{
    // Spawn only when the same stage load also queued the partner's resources.
    BOOL partner = load_latched && offline_solo_raid();
    log_event("create", partner, TRUE);
    class_fixed = FALSE; // the next stage load picks up panel changes
    InterlockedExchange(&stage_partner, partner);
    raid_stage_begin(partner);
    if (!partner)
        return ((unsigned(THISCALL *)(void *))CREATE_FUNC)(episode);
    // Partner level (slot 1 reads +0xb8/+0xc0): the player's, or fixed (level - 1, 0). Restored right after.
    volatile int *net = (volatile int *)(uintptr_t)read_int(NET_SYSTEM);
    int level = net[0xb8 / 4], bonus = net[0xc0 / 4];
    net[0xb8 / 4] = raid.fixed_level ? raid.level - 1 : net[0xb4 / 4];
    net[0xc0 / 4] = raid.fixed_level ? 0 : net[0xbc / 4];
    raid_slot = 1;
    unsigned result = ((unsigned(THISCALL *)(void *))CREATE_FUNC)(episode);
    raid_slot = 0;
    net[0xb8 / 4] = level;
    net[0xc0 / 4] = bonus;
    return result;
}

__attribute__((naked)) static void load_branch_stub(void)
{
    __asm__(
        "cmpl $0, _raid_slot\n\t"
        "jne 1f\n\t"
        "cmpl $0, 0xf4(%ecx)\n\t"
        "je 2f\n\t"
        "push $0x42b82c\n\t"
        "ret\n"
        "2:\n\t"
        "push $0x42b857\n\t"
        "ret\n"
        "1:\n\t"
        "movl _raid_class, %eax\n\t"
        "push $0x42b859\n\t"
        "ret\n\t");
}

__attribute__((naked)) static void create_branch_stub(void)
{
    __asm__(
        "cmpl $0, _raid_slot\n\t"
        "jne 1f\n\t"
        "cmpl $0, 0xf4(%eax)\n\t"
        "je 2f\n\t"
        "push $0x42a84b\n\t"
        "ret\n"
        "2:\n\t"
        "push $0x42a877\n\t"
        "ret\n"
        "1:\n\t"
        "movl _raid_class, %edi\n\t"
        "push $0x42a87c\n\t"
        "ret\n\t");
}

typedef struct {
    uintptr_t site;
    BYTE original[9], patch[9];
    SIZE_T size;
} Site;

static void rel32(BYTE *code, BYTE opcode, uintptr_t site, const void *target, SIZE_T size)
{
    int32_t displacement = (int32_t)((uintptr_t)target - (site + 5));
    code[0] = opcode;
    for (int i = 0; i < 4; ++i)
        code[1 + i] = (BYTE)(displacement >> (8 * i));
    for (SIZE_T i = 5; i < size; ++i)
        code[i] = 0x90;
}

static BOOL same(const BYTE *a, const BYTE *b, SIZE_T size)
{
    for (SIZE_T i = 0; i < size; ++i)
        if (a[i] != b[i])
            return FALSE;
    return TRUE;
}

// All four sites or none: checks every original first, then rolls back on a partial write.
BOOL install_raid(void)
{
    Site sites[] = {
        {LOAD_BRANCH, {0x83, 0xb9, 0xf4, 0, 0, 0, 0, 0x74, 0x2b}, {0}, 9},
        {CREATE_BRANCH, {0x83, 0xb8, 0xf4, 0, 0, 0, 0, 0x74, 0x2c}, {0}, 9},
        {LOAD_CALL, {0xe8, 0x61, 0xf4, 0xff, 0xff}, {0}, 5},
        {CREATE_CALL, {0xe8, 0x5f, 0xf6, 0xff, 0xff}, {0}, 5},
    };
    enum { COUNT = sizeof sites / sizeof *sites };
    rel32(sites[0].patch, 0xe9, LOAD_BRANCH, load_branch_stub, 9);
    rel32(sites[1].patch, 0xe9, CREATE_BRANCH, create_branch_stub, 9);
    rel32(sites[2].patch, 0xe8, LOAD_CALL, (const void *)load_wrapper, 5);
    rel32(sites[3].patch, 0xe8, CREATE_CALL, (const void *)create_wrapper, 5);
    for (int i = 0; i < COUNT; ++i)
        if (!same((const BYTE *)sites[i].site, sites[i].original, sites[i].size))
            return FALSE;
    for (int i = 0; i < COUNT; ++i) {
        if (patch_bytes(sites[i].site, sites[i].original, sites[i].patch, sites[i].size))
            continue;
        while (--i >= 0)
            patch_bytes(sites[i].site, sites[i].patch, sites[i].original, sites[i].size);
        return FALSE;
    }
    return TRUE;
}
