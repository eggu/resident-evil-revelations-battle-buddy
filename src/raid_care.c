// Optional Raid partner behaviour, matched to the reference mod's game paths (Steam 13298487):
// enemy targeting, stage-start voice, detection range, grab escape, damage statistics, herbs and revive.
// Every hook checks raid_stage_live() per call, so campaign, online and other stages keep the original path.
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define CHARA_SYSTEM 0x1169394u // +0x30 first list node, +0x34 end; node +0x10 character, +8 next
#define STATE_REQUEST 0x49cd20u // thiscall(state, id, 0, 0): state +0x2d == 1 refuses
#define HERB_TAKE 0x5c4050u     // thiscall(bag): bag +0xc8 herbs -1, al = one was there
#define FRAME_FUNC 0x49c3b0u
#define NPC_CHECK 0x578f30u     // stdcall(character): AI-controlled, read by enemy targeting and grabs
#define DAMAGE_RECORD 0x899bb0u // thiscall(stats, damage, class, info): stage damage taken

// uPlayer: +0x40 position, +0xe30 1 player / 2 AI, +0xe38/+0xe3c health, +0xe40 max, +0xe1c state bits,
// +0xe80 action state (+0x3c id, 0x32/0x33 downed), +0xfe8 item bag (+0xd0 owner).
#define HP(c) ((volatile float *)((c) + 0xe38))
#define MAX_HP(c) (*(volatile float *)((c) + 0xe40))

volatile LONG revive_holding;
static volatile LONG settings_dirty = 1;
static CRITICAL_SECTION toggle_lock;
static int heals_left;
static DWORD last_heal, hold_start;

typedef struct {
    uintptr_t site;
    BYTE original[6], patched[6];
    int size;
} Bytes;

typedef struct {
    const Bytes *sites;
    int count;
    BOOL ready, on;
    const char *name;
} Toggle;

// Enemies skip AI characters: 0x578f7d `je` -> `jmp` drops our partner (class 0x8001xxxx) from that check.
static const Bytes target_bytes[] = {{0x578f7d, {0x74}, {0xeb}, 1}};
// Partner voice at stage start: treat offline like online for the duo lines (0x880b80 voice pick, 0x4255d7 mode).
static const Bytes voice_bytes[] = {
    {0x880b98, {0x74, 0x55}, {0x90, 0x90}, 2},
    {0x880c06, {0x74, 0x50}, {0x90, 0x90}, 2},
    {0x4255d7, {0x0f, 0x94, 0xc1}, {0xb1, 0x00, 0x90}, 3},
    {0x880b9e, {0x39, 0xb7, 0xf8, 0, 0, 0}, {0x85, 0xf6, 0x90, 0x90, 0x90, 0x90}, 6},
};
static Toggle targetable = {target_bytes, 1, FALSE, FALSE, "enemy_targeting"};
static Toggle voice = {voice_bytes, 4, FALSE, FALSE, "partner_voice"};

#define DETECT_NEAR 0x112a3c8u
#define DETECT_FAR 0x112a3ccu
static BOOL detect_ready;

static void note(const char *what, int value)
{
    if (!bb.log)
        return;
    char line[96];
    wsprintfA(line, "%lu,raid,%s,%d\r\n", GetTickCount(), what, value);
    log_text(line);
}

static BOOL bytes_match(const Bytes *b, BOOL patched)
{
    const BYTE *want = patched ? b->patched : b->original;
    for (int i = 0; i < b->size; ++i)
        if (((const BYTE *)b->site)[i] != want[i])
            return FALSE;
    return TRUE;
}

static void prepare(Toggle *t)
{
    t->ready = TRUE;
    for (int i = 0; i < t->count; ++i)
        t->ready &= bytes_match(&t->sites[i], FALSE);
    note(t->ready ? t->name : "conflict", t->ready ? 1 : (int)t->sites[0].site);
}

static void set_toggle(Toggle *t, BOOL on)
{
    if (!t->ready || t->on == on)
        return;
    for (int i = 0; i < t->count; ++i) {
        const Bytes *b = &t->sites[i];
        if (!patch_bytes(b->site, on ? b->original : b->patched, on ? b->patched : b->original, b->size)) {
            t->ready = FALSE; // someone else changed the bytes: leave them alone from now on
            note("toggle_failed", (int)b->site);
            return;
        }
    }
    t->on = on;
    note(t->name, on);
}

static void set_detection(BOOL live)
{
    if (!detect_ready)
        return;
    *(volatile float *)DETECT_NEAR = live && raid.detect_near > 0 ? raid.detect_near : 500.0f;
    *(volatile float *)DETECT_FAR = live && raid.detect_far > 0 ? raid.detect_far : 1000.0f;
}

// Instant settings; voice only changes at a stage start (it is read when the stage begins).
static void apply_toggles(BOOL live, BOOL stage_start)
{
    EnterCriticalSection(&toggle_lock);
    set_toggle(&targetable, live && raid.targetable);
    if (stage_start || !live)
        set_toggle(&voice, live && raid.voice);
    set_detection(live);
    LeaveCriticalSection(&toggle_lock);
}

void raid_settings_changed(void) { InterlockedExchange(&settings_dirty, 1); }

void raid_poll(void)
{
    static BOOL was_live;
    BOOL live = raid_stage_live();
    if (was_live && !live)
        apply_toggles(FALSE, TRUE);
    was_live = live;
}

// Stage load: the start-of-stage voice may be chosen before the characters are created.
void raid_stage_loading(BOOL partner)
{
    EnterCriticalSection(&toggle_lock);
    set_toggle(&voice, partner && raid.voice);
    LeaveCriticalSection(&toggle_lock);
}

void raid_stage_begin(BOOL partner)
{
    heals_left = raid.heal_items;
    raid_gear_reset(); // the bag built after this picks its weapons again
    last_heal = hold_start = 0;
    InterlockedExchange(&revive_holding, 0);
    apply_toggles(partner, TRUE);
}

// ---- Characters ----
static BYTE *find_character(int kind)
{
    const BYTE *system = *(const BYTE *const *)CHARA_SYSTEM;
    if (!system)
        return NULL;
    const BYTE *node = *(const BYTE *const *)(system + 0x30), *end = *(const BYTE *const *)(system + 0x34);
    for (int i = 0; node && node != end && i < 8; ++i, node = *(const BYTE *const *)(node + 8)) {
        BYTE *chara = *(BYTE *const *)(node + 0x10);
        if (chara && *(const int *)(chara + 0xe30) == kind)
            return chara;
    }
    return NULL;
}

static BOOL downed(const BYTE *chara)
{
    const BYTE *state = *(const BYTE *const *)(chara + 0xe80);
    int id = state ? *(const int *)(state + 0x3c) : 0;
    return id == 0x32 || id == 0x33;
}

static float distance(const BYTE *a, const BYTE *b)
{
    const float *pa = (const float *)(a + 0x40), *pb = (const float *)(b + 0x40);
    float dx = pa[0] - pb[0], dy = pa[1] - pb[1], dz = pa[2] - pb[2];
    float squared = dx * dx + dy * dy + dz * dz, root = squared;
    for (int i = 0; i < 12 && root > 0.0f; ++i) // ponytail: Newton steps, no libm in the build
        root = 0.5f * (root + squared / root);
    return root;
}

static BOOL sane_max(float max) { return max >= 100.0f && max <= 100000.0f; }

// Downed partner back on its feet with revive_health % (game state 0x3b, as the reference mod requests it).
static BOOL revive_partner(BYTE *partner, const char *how)
{
    BYTE *state = *(BYTE **)(partner + 0xe80);
    float max = MAX_HP(partner);
    if (!state || state[0x2d] == 1 || !sane_max(max))
        return FALSE;
    float health = max * (float)raid.revive_health / 100.0f;
    HP(partner)[0] = health;
    HP(partner)[1] = health;
    *(volatile uint32_t *)(partner + 0xe1c) &= 0x7fffffecu;
    BOOL okay = ((unsigned char(THISCALL *)(void *, int, int, int))STATE_REQUEST)(state, 0x3b, 0, 0) != 0;
    note(how, okay);
    return okay;
}

static void auto_heal(BYTE *partner, DWORD now)
{
    float max = MAX_HP(partner), hp = HP(partner)[0];
    if (!raid.heal || !sane_max(max) || hp <= 0 || downed(partner) || hp >= max * (float)raid.heal_at / 100.0f)
        return;
    BOOL unlimited = raid.heal_items >= 99;
    if ((!unlimited && heals_left <= 0) || (last_heal && now - last_heal < (DWORD)raid.heal_cooldown * 1000))
        return;
    float healed = hp + (float)raid.heal_amount;
    HP(partner)[0] = HP(partner)[1] = healed < max ? healed : max;
    last_heal = now;
    if (!unlimited)
        --heals_left;
    note("auto_heal", (int)HP(partner)[0]);
}

static BOOL action_held(void)
{
    static int key;
    if (!key) { // the game's keyboard action key: config.ini [GAME] CommonAction 0x1a-0x33 = A-Z
        WCHAR path[MAX_PATH];
        DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
        int value = -1;
        if (length && length < MAX_PATH - 48) {
            lstrcatW(path, L"\\CAPCOM\\RESIDENT EVIL REVELATIONS\\config.ini");
            value = (int)GetPrivateProfileIntW(L"GAME", L"CommonAction", -1, path);
        }
        key = value >= 0x1a && value <= 0x33 ? value + 0x27 : 'F';
    }
    return (GetAsyncKeyState(key) & 0x8000) || (pad_buttons() & 0x1000 /* XINPUT_GAMEPAD_A */);
}

static void button_revive(BYTE *player, BYTE *partner, DWORD now)
{
    BOOL close_by = raid.revive_button && downed(partner) && HP(player)[0] > 0 &&
                distance(player, partner) <= raid.revive_range;
    if (!close_by || !action_held()) {
        hold_start = 0;
        InterlockedExchange(&revive_holding, close_by);
        return;
    }
    InterlockedExchange(&revive_holding, 1);
    if (!hold_start)
        hold_start = now ? now : 1;
    else if (now - hold_start >= (DWORD)(raid.revive_hold * 1000.0f)) {
        hold_start = 0;
        revive_partner(partner, "revive_button");
    }
}

void raid_tick(void)
{
    if (InterlockedExchange(&settings_dirty, 0) || !raid_stage_live()) {
        apply_toggles(raid_stage_live(), FALSE);
        if (!raid_stage_live()) {
            InterlockedExchange(&revive_holding, 0);
            return;
        }
    }
    BYTE *player = find_character(1), *partner = find_character(2);
    if (!player || !partner)
        return;
    DWORD now = GetTickCount();
    auto_heal(partner, now);
    button_revive(player, partner, now);
}

// ---- Hooks ----
static unsigned THISCALL frame_hook(void *self, int argument)
{
    unsigned result = ((unsigned(THISCALL *)(void *, int))FRAME_FUNC)(self, argument);
    raid_tick();
    return result;
}

// Player herb: also revives a downed partner nearby, or fully heals a hurt one (Raid herbs heal fully).
static unsigned THISCALL herb_hook(BYTE *bag)
{
    unsigned result = ((unsigned(THISCALL *)(void *))HERB_TAKE)(bag);
    if (!(result & 0xff) || !raid_stage_live())
        return result;
    BYTE *player = *(BYTE **)(bag + 0xd0), *partner = find_character(2);
    if (!player || *(const int *)(player + 0xe30) != 1 || !partner)
        return result;
    float range = distance(player, partner), max = MAX_HP(partner);
    if (downed(partner)) {
        if (raid.revive && range <= raid.revive_range)
            revive_partner(partner, "revive_herb");
    } else if (raid.share_heal && range <= raid.share_range && sane_max(max) && HP(partner)[0] > 0 && HP(partner)[0] < max) {
        HP(partner)[0] = HP(partner)[1] = max;
        note("share_heal", (int)max);
    }
    return result;
}

// Grab and other AI checks: our partner breaks free like the game's AI partner even when enemies may target it.
static unsigned char __stdcall npc_check(BYTE *chara)
{
    unsigned char ai = ((unsigned char(__stdcall *)(void *))NPC_CHECK)(chara);
    return ai || (raid.auto_escape && chara && *(const int *)(chara + 0xe30) == 2 && raid_stage_live());
}

int __cdecl skip_damage_record(const BYTE *victim)
{
    return raid.ignore_damage && victim && *(const int *)(victim + 0xe30) == 2 && raid_stage_live();
}

// Replaces `call 0x899bb0` at 0x6cd487 (edi = damaged character, three stack arguments, ret 0xc).
__attribute__((naked)) static void damage_record_stub(void)
{
    __asm__(
        "pushal\n\t"
        "push %edi\n\t"
        "call _skip_damage_record\n\t"
        "add $4, %esp\n\t"
        "test %eax, %eax\n\t"
        "popal\n\t"
        "jne 1f\n\t"
        "push $0x899bb0\n\t"
        "ret\n"
        "1:\n\t"
        "ret $12\n\t");
}

static BOOL redirect(uintptr_t site, uintptr_t original, const void *replacement)
{
    BYTE expected[5] = {0xe8}, patched[5] = {0xe8};
    int32_t from = (int32_t)(original - (site + 5)), to = (int32_t)((uintptr_t)replacement - (site + 5));
    for (int i = 0; i < 4; ++i) {
        expected[1 + i] = (BYTE)(from >> (8 * i));
        patched[1 + i] = (BYTE)(to >> (8 * i));
    }
    return patch_bytes(site, expected, patched, sizeof patched);
}

static const uintptr_t grab_sites[] = {0x4d1f08, 0x512bd3, 0x561df5, 0x561e7e, 0x59a8f3, 0x59bc4d};

static BOOL redirect_all(const uintptr_t *sites, int count, uintptr_t original, const void *replacement)
{
    BYTE expected[5] = {0xe8};
    for (int i = 0; i < count; ++i) {
        int32_t from = (int32_t)(original - (sites[i] + 5));
        for (int k = 0; k < 4; ++k)
            expected[1 + k] = (BYTE)(from >> (8 * k));
        for (int k = 0; k < 5; ++k)
            if (((const BYTE *)sites[i])[k] != expected[k])
                return FALSE;
    }
    for (int i = 0; i < count; ++i)
        if (!redirect(sites[i], original, replacement)) {
            while (--i >= 0)
                redirect(sites[i], (uintptr_t)replacement, (const void *)original);
            return FALSE;
        }
    return TRUE;
}

void install_raid_care(void)
{
    InitializeCriticalSection(&toggle_lock);
    prepare(&targetable);
    prepare(&voice);
    detect_ready = *(const float *)DETECT_NEAR == 500.0f && *(const float *)DETECT_FAR == 1000.0f;
    static const struct {
        const char *name;
        uintptr_t site, original;
        const void *hook;
    } calls[] = {
        {"Raid frame tick", 0x6c984e, FRAME_FUNC, (const void *)frame_hook},
        {"Raid herb sharing", 0x6b8aa9, HERB_TAKE, (const void *)herb_hook},
        {"Raid damage statistics", 0x6cd487, DAMAGE_RECORD, (const void *)damage_record_stub},
    };
    char line[96];
    for (unsigned i = 0; i < sizeof calls / sizeof *calls; ++i) {
        wsprintfA(line, "%s %s.\r\n", calls[i].name, redirect(calls[i].site, calls[i].original, calls[i].hook) ? "hooked" : "patch conflict");
        log_text(line);
    }
    log_text(redirect_all(grab_sites, 6, NPC_CHECK, (const void *)npc_check) ? "Raid grab escape hooked.\r\n" : "Raid grab escape patch conflict.\r\n");
    log_text(detect_ready ? "Raid detection range ready.\r\n" : "Raid detection range conflict.\r\n");
}
