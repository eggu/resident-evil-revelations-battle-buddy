// Which Raid screen is showing, for the partner hint and quick editor (same rule as the reference mod):
// - lobby: offline solo Raid, no characters spawned, none of the Raid menus (character/stage select, My Bag, shop,
//   options, results, data slot, loading) shown, for at least 1 s;
// - pause: offline solo Raid stage (characters spawned) with uGUI_PauseHD shown.
// Read-only: once per Present, and only in offline solo Raid, walk the game's unit list and look for a unit of each
// class that is shown (raid_unit_shown). No game memory is written. Anything unverified leaves the detector off.
#include "common.h"
#include "raid_pick.h"

#define CHARA_SYSTEM 0x1169394u // +0x30 first character node, +0x34 end
#define UNIT_SYSTEM 0x11e0184u  // sUnit: +4 lock, +0x1c locked flag, lines at +0x2c every 0x18, count at +0x620
#define UNIT_LOCKED 0x11e04ecu
#define TEXT_START 0x401000u
#define TEXT_END 0xfbc27bu

typedef struct {
    const char *name;
    uintptr_t vtable, dti; // vtable slot 4 is `mov eax, dti; ret`
} Screen;

enum { PAUSE_SCREEN = 8, SCREEN_COUNT = 9 };
static const Screen screens[SCREEN_COUNT] = {
    {"uGUI_NowLoadingHD", 0x107f5a8, 0x1181624}, {"uGUI_CharaSelect", 0x10846b0, 0x11821f0},
    {"uGUI_StageSelect", 0x1084ac0, 0x1182254},  {"uGUI_MyBagHD", 0x1086ed8, 0x11824e4},
    {"uGUI_Shop", 0x10882b8, 0x1182514},         {"uGUI_OptionTop", 0x1089340, 0x1182598},
    {"uGUI_Result", 0x108a390, 0x118272c},       {"uGUI_DataSlot", 0x108a788, 0x11827b4},
    {"uGUI_PauseHD", 0x10896c0, 0x118261c},
};

static BOOL known; // every class checked at install

static BOOL class_matches(const Screen *s)
{
    const BYTE *get_dti = *(const BYTE *const *)(s->vtable + 0x10);
    return (uintptr_t)get_dti >= TEXT_START && (uintptr_t)get_dti < TEXT_END && get_dti[0] == 0xb8 &&
           *(const uint32_t *)(get_dti + 1) == s->dti && get_dti[5] == 0xc3;
}

void install_raid_screen(void)
{
    int matched = 0;
    for (int s = 0; s < SCREEN_COUNT; ++s) {
        if (class_matches(&screens[s])) {
            ++matched;
            continue;
        }
        char line[96];
        wsprintfA(line, "Raid screen hints: %s class differs.\r\n", screens[s].name);
        log_text(line);
    }
    known = matched == SCREEN_COUNT;
    char line[112];
    wsprintfA(line, "Raid screen hints: read-only unit scan, %d of %d screen classes known%s.\r\n", matched,
              SCREEN_COUNT, known ? "" : "; hints off");
    log_text(line);
}

// Bit s set when a unit of screens[s] is shown; -1 when the unit list is busy or unreadable.
static int shown_screens(void)
{
    BYTE *units = *(BYTE *const *)UNIT_SYSTEM;
    if (!units)
        return -1;
    CRITICAL_SECTION *lock = (CRITICAL_SECTION *)(units + 4);
    BOOL locked = *(const BYTE *)(units + 0x1c) || *(const BYTE *)UNIT_LOCKED;
    if (locked && !TryEnterCriticalSection(lock))
        return -1;
    int shown = 0;
    unsigned lines = *(const unsigned *)(units + 0x620);
    for (unsigned i = 0; i < lines && i < 64; ++i) {
        const BYTE *unit = *(const BYTE *const *)(units + 0x2c + i * 0x18);
        for (int steps = 0; unit && steps < 4096; ++steps, unit = *(const BYTE *const *)(unit + 0x14)) {
            uintptr_t vtable = *(const uintptr_t *)unit;
            for (int s = 0; s < SCREEN_COUNT; ++s)
                if (vtable == screens[s].vtable && raid_unit_shown(*(const unsigned *)(unit + 0xc)))
                    shown |= 1 << s;
        }
    }
    if (locked)
        LeaveCriticalSection(lock);
    return shown;
}

static int stage_characters(void) // 1 spawned, 0 none, -1 unknown
{
    const BYTE *system = *(const BYTE *const *)CHARA_SYSTEM;
    if (!system)
        return -1;
    return *(const void *const *)(system + 0x30) != *(const void *const *)(system + 0x34);
}

// Render thread, once per Present. Campaign and online return before the unit list is touched.
int raid_screen(void)
{
    static DWORD lobby_since;
    static int last_shown = -1; // kept while the unit list is busy
    int offline = known && raid_offline_solo();
    if (!offline) {
        lobby_since = 0, last_shown = -1;
        return RAID_SCREEN_NONE;
    }
    int shown = shown_screens();
    shown = shown >= 0 ? (last_shown = shown) : last_shown;
    int characters = stage_characters(), menu = shown >= 0 && (shown & ((1 << PAUSE_SCREEN) - 1)) != 0;
    int pause = shown >= 0 && (shown >> PAUSE_SCREEN & 1);
    DWORD now = GetTickCount();
    if (shown < 0 || characters != 0 || menu)
        lobby_since = 0;
    else if (!lobby_since)
        lobby_since = now ? now : 1;
    int rule = raid_screen_rule(shown >= 0, offline, characters, pause, menu, lobby_since ? now - lobby_since : 0);
    return rule == RAID_RULE_LOBBY ? RAID_SCREEN_LOBBY : rule == RAID_RULE_PAUSE ? RAID_SCREEN_PAUSE : RAID_SCREEN_NONE;
}
