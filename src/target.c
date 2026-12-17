// Give up on a target the partner cannot shoot. The game keeps a target (+0x7c) until it dies, leaves the area or
// goes past [0x112a3d0] (think slot 18, 0x60ccb0), and while the partner is engaged it skips the enemy scan
// (0x61f39e), so an enemy behind cover or out of weapon range pins it and nearer enemies are never picked.
// A target with no shot fired (+0x494 unchanged) for bb.give_up seconds is dropped and not proposed again for a while,
// unless nothing else is proposed meanwhile (RE5 Battle Buddy avoid_targets: with nothing else to fight, keep it).
// Halfway there it first moves. The game has no move for a blocked line of fire, so a spot is picked beside or ahead
// of the partner that it can walk to in a straight line and that sees the target, within reach of the player, using the
// enemy scan's ray test (0x6ebaa0); the combat move (cNpcThinkCombat slot 12, 0x610740, returns the move mode for
// mgr+8: 0 stand, 2 run, 3 walk while aiming) is then sent there. With a clear line (range, not cover) or no such spot: cNpcThinkCombat slot 12 (0x610740) walks toward a target beyond [0x112a4d4] 1000 cm
// (until [0x112a4d8] 700, move state 4; the 7.5/12 m leash to the player still applies), so those are lowered until a
// shot is fired, to step out of the blocked line or into range.
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define PROPOSE 0x617a10u // (manager, enemy, priority, force): pending target +0x8c/+0x94/+0x98
static const uintptr_t drop_sites[] = {0x61960f /* current target */, 0x619673 /* pending target */};
static const uintptr_t propose_sites[] = {0x61be70, 0x61c3b6};
enum { IGNORE_MS = 4000, ALONE_MS = 1500 };
static const uintptr_t approach_data[] = {0x112a4d4, 0x112a4d8};
static const float approach_original[] = {1000.0f, 700.0f}, approach_close[] = {500.0f, 350.0f};
static BOOL approach_ready, approaching;
#define RAYCAST 0x6ebaa0u   // [0x11e06b0] world: (from, to, out, 1, 0, 0xc, mask) -> 0 when the line is clear
#define RAY_MASK 0x614a60u  // (manager) -> the mask the enemy scan passes
#define SET_DESTINATION 0x60c4c0u // (think, vec4): the combat move's destination
#define COMBAT_MOVE 0x610740u
static const uintptr_t combat_move_slots[] = {0x102c6f8, 0x102ce00, 0x102d178, 0x102d960, 0x102db50, 0x102ddf8};
// Game fire timers (tiny timers: +0x10 bit0 started, bit1 expired): burst pause, first shot, re-engage. While one runs
// the partner is waiting on purpose, so that time does not count as "cannot shoot".
static const unsigned fire_timers[] = {0x57c, 0x590, 0x5a4};
static const float spot_sides[][2] = {{250, 0}, {-250, 0}, {450, 0}, {-450, 0}, {250, 300}, {-250, 300}, {0, 300}};
static const float leash = 650.0f; // cm from the player; the combat move turns back at 750
static float spot[4];
static BOOL moving; // the combat move goes to spot

// ponytail: one AI partner (campaign or Raid), so one watched target and one ignored enemy (compared, never dereferenced).
static const BYTE *watched, *ignored;
static int watched_shots;
static DWORD watched_since, ignored_until, ignored_at, other_at;

static BOOL ai_partner(const BYTE *manager)
{
    const BYTE *owner = manager ? *(const BYTE *const *)(manager + 0x68) : NULL;
    return owner && *(const int *)(owner + 0xe30) == 2; // campaign partner or the Raid bot (Partner Raid Mode)
}

static BOOL is_ignored(const BYTE *enemy, DWORD now)
{
    return enemy && enemy == ignored && (int)(ignored_until - now) > 0;
}

static void approach(BOOL on)
{
    if (!approach_ready || approaching == on)
        return;
    approaching = on;
    for (int i = 0; i < 2; ++i)
        *(volatile float *)approach_data[i] = on ? approach_close[i] : approach_original[i];
}

static BOOL line_clear(const BYTE *manager, const float *from, float from_up, const float *to, float to_up)
{
    void *world = *(void *const *)0x11e06b0;
    if (!world)
        return FALSE;
    int mask = ((int (THISCALL *)(const BYTE *))RAY_MASK)(manager);
    float a[4] __attribute__((aligned(16))) = {from[0], from[1] + from_up, from[2], 0};
    float b[4] __attribute__((aligned(16))) = {to[0], to[1] + to_up, to[2], 0};
    float out[16] __attribute__((aligned(16))) = {0};
    return ((int (THISCALL *)(void *, float *, float *, float *, int, int, int, int))RAYCAST)(world, a, b, out, 1, 0, 0xc,
                                                                                         mask) == 0;
}

// First spot (nearest offsets first) the partner can walk to straight and that sees the target's aim point.
static BOOL pick_spot(const BYTE *manager, const BYTE *enemy)
{
    const BYTE *self = *(const BYTE *const *)(manager + 0x68), *player = *(const BYTE *const *)(manager + 0x6c);
    const float *at = (const float *)(self + 0xe0);
    float aim[4] __attribute__((aligned(16)));
    ((float *(THISCALL *)(const BYTE *, float *))(*(void *const *const *)enemy)[0xc8 / 4])(enemy, aim);
    float dx = aim[0] - at[0], dz = aim[2] - at[2], length = __builtin_sqrtf(dx * dx + dz * dz);
    if (length < 1.0f || line_clear(manager, at, 150, aim, 10))
        return FALSE; // a clear line: range or timing, not cover
    dx /= length, dz /= length;
    for (unsigned i = 0; i < sizeof spot_sides / sizeof *spot_sides; ++i) {
        float side = spot_sides[i][0], ahead = spot_sides[i][1];
        float c[4] = {at[0] - dz * side + dx * ahead, at[1], at[2] + dx * side + dz * ahead, 0};
        if (player) {
            const float *p = (const float *)(player + 0xe0);
            float px = c[0] - p[0], pz = c[2] - p[2];
            if (px * px + pz * pz > leash * leash)
                continue;
        }
        if (line_clear(manager, at, 50, c, 50) && line_clear(manager, c, 150, aim, 10)) {
            spot[0] = c[0], spot[1] = c[1], spot[2] = c[2], spot[3] = 0;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL waiting_to_fire(const BYTE *manager)
{
    for (unsigned i = 0; i < sizeof fire_timers / sizeof *fire_timers; ++i)
        if ((*(const DWORD *)(manager + fire_timers[i] + 0x10) & 3) == 1)
            return TRUE;
    return FALSE;
}

static void stop_moving(void)
{
    moving = FALSE;
    approach(FALSE);
}

static void log_drop(const char *event, const BYTE *manager, const BYTE *enemy, DWORD idle)
{
    if (!bb.log)
        return;
    const float *a = (const float *)(*(const BYTE *const *)(manager + 0x68) + 0xe0), *b = (const float *)(enemy + 0xe0);
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2], d2 = dx * dx + dy * dy + dz * dz, d = d2;
    for (int n = 0; n < 12 && d > 0.0f; ++n) // ponytail: Newton sqrt, log-only, no libm
        d = 0.5f * (d + d2 / d);
    char line[96];
    wsprintfA(line, "%lu,%s,%d,%lu\r\n", GetTickCount(), event, (int)d, idle);
    log_text(line);
}

static unsigned char THISCALL drop_check(BYTE *think, const BYTE *enemy)
{
    unsigned char (THISCALL *game)(BYTE *, const BYTE *) = (*(void ***)think)[0x48 / 4];
    const BYTE *manager = *(const BYTE *const *)(think + 4);
    unsigned char gone = game(think, enemy);
    if (ai_partner(manager))
        refill_ammo(manager); // runs while the partner holds a target, empty or not
    if ((approaching || moving) && bb.give_up <= 0.0f)
        stop_moving();
    if (bb.give_up <= 0.0f || !ai_partner(manager))
        return gone;
    if (gone) {
        if (enemy == watched)
            stop_moving();
        return gone;
    }
    DWORD now = GetTickCount();
    static DWORD last_check;
    if (now - last_check > 1000) // checks run every frame in play; a gap is a pause or menu, not idle time
        watched_since += now - last_check;
    last_check = now;
    if (is_ignored(enemy, now))
        return 1;
    if (enemy != *(const BYTE *const *)(manager + 0x7c))
        return 0;
    int shots = *(const int *)(manager + 0x494);
    if (enemy != watched || shots != watched_shots || waiting_to_fire(manager)) {
        watched = enemy, watched_shots = shots, watched_since = now;
        stop_moving();
        return 0;
    }
    DWORD idle = now - watched_since, limit = (DWORD)(bb.give_up * 1000.0f);
    if (idle < limit) {
        if (idle >= limit / 2 && !approaching && !moving) {
            if ((moving = pick_spot(manager, enemy)))
                log_drop("target_reposition", manager, enemy, idle);
            else
                approach(TRUE), log_drop("target_approach", manager, enemy, idle);
        }
        return 0;
    }
    stop_moving();
    log_drop("target_drop", manager, enemy, idle);
    ignored = enemy, ignored_at = now, ignored_until = now + IGNORE_MS, watched = NULL;
    return 1;
}

static void THISCALL propose(BYTE *manager, const BYTE *enemy, int priority, int force)
{
    DWORD now = GetTickCount();
    if (bb.give_up > 0.0f && enemy && ai_partner(manager)) {
        if ((approaching || moving) && now - watched_since > (DWORD)(bb.give_up * 1000.0f) + 1000)
            stop_moving(); // the target went away without a drop check
        if (!is_ignored(enemy, now))
            other_at = now;
        else if ((int)(other_at - ignored_at) > 0 || now - ignored_at < ALONE_MS)
            return;
        else
            ignored = NULL; // the only enemy in sight: fight it again
    }
    ((void (THISCALL *)(BYTE *, const BYTE *, int, int))PROPOSE)(manager, enemy, priority, force);
}

// Stand (0) or approach (4) states only; backing off, melee and returning to the player stay the game's.
// A staggered target within reach comes first (melee.c).
static int THISCALL combat_move(BYTE *think)
{
    int mode = ((int (THISCALL *)(BYTE *))COMBAT_MOVE)(think);
    const BYTE *manager = *(const BYTE *const *)(think + 4);
    int *state = (int *)(think + 0x44);
    if (ai_partner(manager)) {
        melee_seen(think);
        if (melee_rush(think, &mode))
            return mode;
    }
    if (!moving || (*state != 0 && *state != 4) || !ai_partner(manager) ||
        *(const BYTE *const *)(manager + 0x7c) != watched)
        return mode;
    const float *at = (const float *)(*(const BYTE *const *)(manager + 0x68) + 0xe0);
    float dx = spot[0] - at[0], dz = spot[2] - at[2];
    if (dx * dx + dz * dz < 80.0f * 80.0f)
        return 0; // there: hold the spot and keep aiming
    float destination[4] __attribute__((aligned(16))) = {spot[0], spot[1], spot[2], 0};
    ((void (THISCALL *)(BYTE *, float *))SET_DESTINATION)(think, destination);
    *state = 4;
    return 3; // walk while aiming, as the game's approach does (0x610e30)
}

static BOOL patch_call(uintptr_t site, const BYTE *expected, const void *stub)
{
    BYTE patched[5] = {0xe8};
    int32_t to = (int32_t)((uintptr_t)stub - (site + 5));
    for (int b = 0; b < 4; ++b)
        patched[1 + b] = (BYTE)(to >> (8 * b));
    return patch_bytes(site, expected, patched, sizeof patched);
}

BOOL install_target(void)
{
    static const BYTE virtual_call[5] = {0x8b, 0x42, 0x48, 0xff, 0xd0}; // mov eax, [edx+0x48]; call eax
    BOOL applied = TRUE;
    approach_ready = TRUE;
    for (int i = 0; i < 2; ++i)
        approach_ready &= *(const float *)approach_data[i] == approach_original[i];
    for (unsigned i = 0; i < sizeof drop_sites / sizeof *drop_sites; ++i)
        applied &= patch_call(drop_sites[i], virtual_call, (const void *)drop_check);
    for (unsigned i = 0; i < sizeof propose_sites / sizeof *propose_sites; ++i) {
        BYTE expected[5] = {0xe8};
        int32_t from = (int32_t)(PROPOSE - (propose_sites[i] + 5));
        for (int b = 0; b < 4; ++b)
            expected[1 + b] = (BYTE)(from >> (8 * b));
        applied &= patch_call(propose_sites[i], expected, (const void *)propose);
    }
    const uintptr_t game_move = COMBAT_MOVE, our_move = (uintptr_t)combat_move;
    for (unsigned i = 0; i < sizeof combat_move_slots / sizeof *combat_move_slots; ++i)
        applied &= patch_bytes(combat_move_slots[i], &game_move, &our_move, sizeof our_move);
    log_text("tick_ms,target_drop|target_approach|target_reposition,distance_cm,idle_ms\r\n");
    return applied;
}
