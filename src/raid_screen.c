// Which Raid screen is showing, for the partner hint and quick editor (same rule as the reference mod):
// - lobby: offline solo Raid, no characters spawned, none of the Raid menus (character/stage select, My Bag, shop,
//   options, results, data slot, loading) active in the last 3 frames, for at least 1 s;
// - pause: offline solo Raid stage (characters spawned) with uGUI_PauseHD active in the last 3 frames.
// A screen is active when any of its vtable entries ran recently: each entry of these 9 classes goes through a
// 16-byte thunk that stores the frame number. Anything unverified leaves the detector off (RAID_SCREEN_NONE).
#include "common.h"
#include "raid_pick.h"

#define CHARA_SYSTEM 0x1169394u // +0x30 first character node, +0x34 end
#define TEXT_START 0x401000u
#define TEXT_END 0xfbc27bu

typedef struct {
    const char *name;
    uintptr_t vtable, dti; // vtable slot 4 is `mov eax, dti; ret`
    int entries;
} Screen;

enum { PAUSE_SCREEN = 8, SCREEN_COUNT = 9 };
static const Screen screens[SCREEN_COUNT] = {
    {"uGUI_NowLoadingHD", 0x107f5a8, 0x1181624, 54}, {"uGUI_CharaSelect", 0x10846b0, 0x11821f0, 62},
    {"uGUI_StageSelect", 0x1084ac0, 0x1182254, 61},  {"uGUI_MyBagHD", 0x1086ed8, 0x11824e4, 61},
    {"uGUI_Shop", 0x10882b8, 0x1182514, 61},         {"uGUI_OptionTop", 0x1089340, 0x1182598, 61},
    {"uGUI_Result", 0x108a390, 0x118272c, 54},       {"uGUI_DataSlot", 0x108a788, 0x11827b4, 54},
    {"uGUI_PauseHD", 0x10896c0, 0x118261c, 54},
};

volatile LONG raid_screen_frame; // bumped once per Present
static volatile LONG last_seen[SCREEN_COUNT];
static uintptr_t originals[SCREEN_COUNT][62];
static BOOL watching[SCREEN_COUNT];

static BOOL class_matches(const Screen *s)
{
    const BYTE *get_dti = *(const BYTE *const *)(s->vtable + 0x10);
    if ((uintptr_t)get_dti < TEXT_START || (uintptr_t)get_dti >= TEXT_END || get_dti[0] != 0xb8 ||
        *(const uint32_t *)(get_dti + 1) != s->dti || get_dti[5] != 0xc3)
        return FALSE;
    for (int i = 0; i < s->entries; ++i) {
        uintptr_t entry = *(const uintptr_t *)(s->vtable + 4 * i);
        if (entry < TEXT_START || entry >= TEXT_END) // another hook already sits here: leave the class alone
            return FALSE;
    }
    return TRUE;
}

// mov eax,[raid_screen_frame] / mov [last_seen+i],eax / jmp [original]: eax is free at a virtual call's entry.
static void write_thunk(BYTE *code, int screen, const uintptr_t *original)
{
    uintptr_t frame = (uintptr_t)&raid_screen_frame, seen = (uintptr_t)&last_seen[screen], target = (uintptr_t)original;
    code[0] = 0xa1;
    *(uint32_t *)(code + 1) = (uint32_t)frame;
    code[5] = 0xa3;
    *(uint32_t *)(code + 6) = (uint32_t)seen;
    code[10] = 0xff, code[11] = 0x25;
    *(uint32_t *)(code + 12) = (uint32_t)target;
}

void install_raid_screen(void)
{
    int total = 0;
    for (int i = 0; i < SCREEN_COUNT; ++i)
        total += screens[i].entries;
    BYTE *thunks = VirtualAlloc(NULL, (SIZE_T)total * 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!thunks) {
        log_text("Raid screen hints off: no thunk memory.\r\n");
        return;
    }
    int classes = 0;
    BYTE *next = thunks;
    for (int s = 0; s < SCREEN_COUNT; ++s) {
        const Screen *screen = &screens[s];
        if (!class_matches(screen)) {
            char line[96];
            wsprintfA(line, "Raid screen hints: %s vtable differs; skipped.\r\n", screen->name);
            log_text(line);
            continue;
        }
        DWORD old, unused;
        SIZE_T size = (SIZE_T)screen->entries * 4;
        if (!VirtualProtect((void *)screen->vtable, size, PAGE_READWRITE, &old))
            continue;
        for (int i = 0; i < screen->entries; ++i) {
            uintptr_t *slot = (uintptr_t *)(screen->vtable + 4 * i);
            originals[s][i] = *slot;
            write_thunk(next, s, &originals[s][i]);
            InterlockedExchange((volatile LONG *)slot, (LONG)(uintptr_t)next);
            next += 16;
        }
        VirtualProtect((void *)screen->vtable, size, old, &unused);
        watching[s] = TRUE;
        ++classes;
    }
    char line[96];
    wsprintfA(line, "Raid screen hints: %d of %d screens watched.\r\n", classes, SCREEN_COUNT);
    log_text(line);
}

static BOOL recent(int screen) { return watching[screen] && last_seen[screen] && raid_screen_frame - last_seen[screen] <= 3; }

static int stage_characters(void) // 1 spawned, 0 none, -1 unknown
{
    const BYTE *system = *(const BYTE *const *)CHARA_SYSTEM;
    if (!system)
        return -1;
    return *(const void *const *)(system + 0x30) != *(const void *const *)(system + 0x34);
}

// Render thread, once per frame after raid_screen_frame was bumped.
int raid_screen(void)
{
    static DWORD lobby_since;
    BOOL all = TRUE;
    for (int i = 0; i < SCREEN_COUNT; ++i)
        all &= watching[i];
    int characters = stage_characters(), offline = all && raid_offline_solo(), menu = 0;
    for (int i = 0; i < PAUSE_SCREEN; ++i)
        menu |= recent(i);
    DWORD now = GetTickCount();
    if (!all || !offline || characters != 0 || menu)
        lobby_since = 0;
    else if (!lobby_since)
        lobby_since = now ? now : 1;
    int rule = raid_screen_rule(all, offline, characters, recent(PAUSE_SCREEN), menu, lobby_since ? now - lobby_since : 0);
    return rule == RAID_RULE_LOBBY ? RAID_SCREEN_LOBBY : rule == RAID_RULE_PAUSE ? RAID_SCREEN_PAUSE : RAID_SCREEN_NONE;
}
