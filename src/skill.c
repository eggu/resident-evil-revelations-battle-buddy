// Partner skill: scales the cNpcLevelTable timings the think manager reads and its sensing intervals.
#include "common.h"

#define THISCALL __attribute__((thiscall))
#define LEVEL_FLOAT 0x8c7a60u // cTableUser::getFloat(column, row) -> frames
#define LEVEL_INT 0x8c7940u   // cTableUser::getInt(column, row)

// Manager call sites (all verified as `call LEVEL_*` before patching).
// Weapon columns: handgun 8, 0x80050300 12, 0x80050200 16, 0x80050400 20, 0x80050100 24;
// +0 shots per burst, +1 frames between shots, +2 frames between bursts. 0x1c = first-shot delay.
static const uintptr_t float_sites[] = {
    0x614ffa, 0x615031, 0x615055, 0x615079, 0x61509d, // shot interval (0x614f70)
    0x61514a, 0x615181, 0x6151a5, 0x6151c9, 0x6151ed, // burst pause (0x6150c0)
    0x615a17, 0x615d90, 0x61bdb3, 0x61ede7, 0x61ee9f, 0x61ef43, 0x61f00a, 0x61f2ba, // reaction
};
enum { FLOAT_SITES = sizeof float_sites / sizeof *float_sites, SHARED_FIRST = 10 };
// Partner Raid Mode (dinput8.dll) redirects these to its multiplier hooks (call original, then scale in Raid).
// Battle Buddy takes them back so the Raid partner's behaviour follows Battle Buddy alone; PRM keeps the character
// and weapon setup. Callers of 0x614e30 (burst size), 0x614f70 (shot interval), 0x6150c0 (burst pause):
static const uintptr_t prm_sites[][2] = {
    {0x6159b7, 0x614e30}, {0x615d30, 0x614e30}, {0x61bd53, 0x614e30}, {0x61ed87, 0x614e30}, {0x61ee3f, 0x614e30},
    {0x61eee3, 0x614e30}, {0x61efab, 0x614e30}, {0x61f25b, 0x614e30}, {0x615c68, 0x614f70}, {0x615c5a, 0x6150c0},
};
static const uintptr_t int_sites[] = {0x614eb2, 0x614ee4, 0x614f04, 0x614f24, 0x614f44}; // 0x614e30
#define REACTION_COLUMN 0x1c

// Manager .data timers: sensing raycasts 0.5/0.5/0.3 s, target check 1 s, re-target 1 s, enemy scan 1 s
// (cNpcThinkBase slot 16 0x60c470 -> manager timer +0x554), and the post-burst re-engage wait by distance 1/2/4 s (0x6191f0).
static const uintptr_t think_data[] = {0x112a848, 0x112a84c, 0x112a850, 0x112a858, 0x112a87c, 0x112a3d4};
static const float think_original[] = {0.5f, 0.5f, 0.3f, 1.0f, 1.0f, 1.0f};
enum { THINK_COUNT = sizeof think_data / sizeof *think_data };
// Enemy scan (cNpcThinkBase slot 17 0x60d330): enemies within 5 m (close) or 10 m with line of sight become targets;
// a target past 12 m is dropped (slot 14 0x60cc70). All three grow together so a found target is not dropped at once.
static const uintptr_t search_data[] = {0x112a3c8, 0x112a3cc, 0x112a3d0};
static const float search_original[] = {500.0f, 1000.0f, 1200.0f};
// Partner Raid Mode's DetectNear/DetectFar write the first two in Raid and restore 500/1000 after; apply_skill wins.
static const uintptr_t reengage_data[] = {0x112a8b4, 0x112a8b8, 0x112a8bc};
static const float reengage_original[] = {1.0f, 2.0f, 4.0f};

static const WCHAR *const scale_keys[SKILL_COUNT] = {L"Reaction", L"ShotInterval", L"BurstPause", L"BurstSize", L"ThinkInterval", L"Damage", L"SearchRange"};
// Original, Regular, Veteran, Professional. Lower time scales = faster partner; BurstSize multiplies shots.
// Damage is the share of normal weapon damage the partner deals; 0 keeps the game's own partner rate.
// SearchRange multiplies the distances at which the partner notices enemies by itself.
const float skill_presets[PRESET_COUNT][SKILL_COUNT] = {
    {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f},
    {0.8f, 0.9f, 0.8f, 1.25f, 0.8f, 0.25f, 1.5f},
    {0.5f, 0.75f, 0.6f, 1.5f, 0.6f, 0.5f, 2.0f},
    {0.25f, 0.6f, 0.4f, 2.0f, 0.4f, 1.0f, 2.5f},
};
const float skill_maximum[SKILL_COUNT] = {2.0f, 2.0f, 2.0f, 5.0f, 2.0f, 2.0f, 4.0f};
float partner_damage; // read by partner_damage_stub; mirrors bb.skill[SKILL_DAMAGE]
static BOOL data_ready;
static BOOL seen[0x20][4];

void load_skill(const WCHAR *ini_path)
{
    bb.preset = (int)decimal_setting(ini_path, L"Skill", L"Preset", 2.0f, 0.0f, PRESET_COUNT - 1);
    for (int i = 0; i < SKILL_COUNT; ++i)
        bb.skill[i] = decimal_setting(ini_path, L"Skill", scale_keys[i], skill_presets[bb.preset][i],
                                     i == SKILL_DAMAGE ? 0.0f : i == SKILL_SEARCH ? 0.5f : 0.1f, skill_maximum[i]);
}

static int weapon_part(int column)
{
    return column >= 8 && column < 0x1c ? (column - 8) % 4 : -1;
}

static void log_once(int column, int row, int original, int adjusted)
{
    if (!bb.log || column < 0 || column >= 0x20 || row < 0 || row >= 4 || seen[column][row])
        return;
    seen[column][row] = TRUE;
    char line[96];
    wsprintfA(line, "%lu,level_table,%d,%d,%d,%d\r\n", GetTickCount(), column, row, original, adjusted);
    log_text(line);
}

static float THISCALL level_float(void *table, int column, int row)
{
    float value = ((float (THISCALL *)(void *, int, int))LEVEL_FLOAT)(table, column, row);
    int part = weapon_part(column);
    float factor = column == REACTION_COLUMN ? bb.skill[SKILL_REACTION]
                   : part == 1                 ? bb.skill[SKILL_SHOT]
                   : part == 2                 ? bb.skill[SKILL_PAUSE]
                                               : 1.0f;
    log_once(column, row, (int)value, (int)(value * factor));
    return value * factor;
}

static int THISCALL level_int(void *table, int column, int row)
{
    int value = ((int (THISCALL *)(void *, int, int))LEVEL_INT)(table, column, row);
    int adjusted = value;
    if (weapon_part(column) == 0 && value > 0) {
        adjusted = (int)(value * bb.skill[SKILL_BURST] + 0.5f);
        if (adjusted < 1)
            adjusted = 1;
    }
    log_once(column, row, value, adjusted);
    return adjusted;
}

static BOOL redirect_call(uintptr_t site, uintptr_t original, const void *replacement)
{
    BYTE expected[5] = {0xe8}, patched[5] = {0xe8};
    int32_t from = (int32_t)(original - (site + 5)), to = (int32_t)((uintptr_t)replacement - (site + 5));
    for (int i = 0; i < 4; ++i) {
        expected[1 + i] = (BYTE)(from >> (8 * i));
        patched[1 + i] = (BYTE)(to >> (8 * i));
    }
    return patch_bytes(site, expected, patched, sizeof patched);
}

static uintptr_t call_target(uintptr_t site)
{
    const BYTE *code = (const BYTE *)site;
    return code[0] == 0xe8 ? site + 5 + (uintptr_t)(int32_t)(code[1] | code[2] << 8 | code[3] << 16 | (uint32_t)code[4] << 24) : 0;
}

// Points a call site at `target` whatever it calls now (the game, or Partner Raid Mode's hook).
static BOOL reclaim_call(uintptr_t site, uintptr_t target)
{
    uintptr_t now = call_target(site);
    return now && (now == target || redirect_call(site, now, (const void *)target));
}

static DWORD WINAPI install_shared_reaction(LPVOID unused)
{
    (void)unused;
    // Partner Raid Mode patches these only while they still hold `call 0x8c7a60`: let it go first, then take them back.
    DWORD start = GetTickCount();
    for (;;) {
        BOOL taken = TRUE;
        for (int i = SHARED_FIRST; i < FLOAT_SITES; ++i)
            taken &= call_target(float_sites[i]) != LEVEL_FLOAT;
        DWORD waited = GetTickCount() - start;
        if (taken || waited >= 20000 || (waited >= 3000 && !partner_bot_loaded()))
            break;
        Sleep(100);
    }
    BOOL applied = TRUE;
    int taken_back = 0;
    for (int i = SHARED_FIRST; i < FLOAT_SITES; ++i) {
        taken_back += call_target(float_sites[i]) != LEVEL_FLOAT;
        applied &= reclaim_call(float_sites[i], (uintptr_t)level_float);
    }
    for (unsigned i = 0; i < sizeof prm_sites / sizeof *prm_sites; ++i) {
        taken_back += call_target(prm_sites[i][0]) != prm_sites[i][1];
        applied &= reclaim_call(prm_sites[i][0], prm_sites[i][1]);
    }
    char line[96];
    wsprintfA(line, "Reaction hooks %s (%d calls taken back from Partner Raid Mode or another mod).\r\n", applied ? "enabled" : "conflict", taken_back);
    log_text(line);
    return 0;
}

static BOOL same_floats(const uintptr_t *addresses, const float *originals, int count)
{
    BOOL same = TRUE;
    for (int i = 0; i < count; ++i)
        same &= *(const float *)addresses[i] == originals[i];
    return same;
}

static void write_floats(const uintptr_t *addresses, const float *originals, int count, float factor)
{
    for (int i = 0; i < count; ++i)
        *(volatile float *)addresses[i] = originals[i] * factor;
}

// The .data timers are verified once at install and then rewritten every frame (refresh_raid_mode), so Battle Buddy
// also overrides Partner Raid Mode's search range in Raid. Damage reaches the Raid partner too (0x6a7c20: +0xe30 == 2).
void apply_skill(void)
{
    partner_damage = bb.skill[SKILL_DAMAGE];
    if (!data_ready)
        return;
    write_floats(think_data, think_original, THINK_COUNT, bb.skill[SKILL_THINK]);
    write_floats(search_data, search_original, 3, bb.skill[SKILL_SEARCH]);
    write_floats(reengage_data, reengage_original, 3, bb.skill[SKILL_PAUSE]);
}

// uEnemyBase damage (0x6ccd10, shared by all enemies) scales hits from the AI partner by the hit's +0x84 rate,
// which leaves enemy HP untouched in the campaign. Replaces `movss xmm0, [ebx+0x84]` at 0x6ccddc.
__attribute__((naked)) static void partner_damage_stub(void)
{
    __asm__(
        "movss 0x84(%ebx), %xmm0\n\t"
        "cmpl $0, _partner_damage\n\t"
        "je 1f\n\t"
        "movss _partner_damage, %xmm0\n\t"
        "1:\n\t"
        "push $0x6ccde4\n\t"
        "ret\n\t");
}

static BOOL install_partner_damage(void)
{
    static const BYTE original[] = {0xf3, 0x0f, 0x10, 0x83, 0x84, 0x00, 0x00, 0x00};
    BYTE jump[8] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    int32_t displacement = (int32_t)((uintptr_t)partner_damage_stub - (0x6ccddc + 5));
    for (int i = 0; i < 4; ++i)
        jump[1 + i] = (BYTE)(displacement >> (8 * i));
    return patch_bytes(0x6ccddc, original, jump, sizeof jump);
}

void install_skill(void)
{
    log_text(install_partner_damage() ? "Partner damage hook enabled.\r\n" : "Partner damage patch conflict.\r\n");
    char line[160];
    wsprintfA(line, "Skill scales x1000: reaction %d, shot %d, pause %d, burst %d, think %d, search %d\r\n",
              (int)(bb.skill[SKILL_REACTION] * 1000), (int)(bb.skill[SKILL_SHOT] * 1000), (int)(bb.skill[SKILL_PAUSE] * 1000),
              (int)(bb.skill[SKILL_BURST] * 1000), (int)(bb.skill[SKILL_THINK] * 1000), (int)(bb.skill[SKILL_SEARCH] * 1000));
    log_text(line);
    BOOL applied = TRUE;
    for (int i = 0; i < SHARED_FIRST; ++i)
        applied &= redirect_call(float_sites[i], LEVEL_FLOAT, (const void *)level_float);
    HANDLE thread = CreateThread(NULL, 0, install_shared_reaction, NULL, 0, NULL);
    if (thread)
        CloseHandle(thread);
    else
        install_shared_reaction(NULL);
    for (unsigned i = 0; i < sizeof int_sites / sizeof *int_sites; ++i)
        applied &= redirect_call(int_sites[i], LEVEL_INT, (const void *)level_int);
    log_text(applied ? "Level table hooks enabled.\r\n" : "Level table hook conflict.\r\n");
    data_ready = same_floats(think_data, think_original, THINK_COUNT) && same_floats(reengage_data, reengage_original, 3);
    apply_skill();
    log_text(data_ready ? "Think intervals and search range scaled.\r\n" : "Think interval patch conflict.\r\n");
    log_text("tick_ms,level_table,column,row,original_frames,adjusted\r\n");
}
