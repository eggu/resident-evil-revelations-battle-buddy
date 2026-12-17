// Shared between the C game patches and the C++ settings panel.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

#define BB_VERSION "1.0.0"

#ifdef __cplusplus
extern "C" {
#endif

enum { SKILL_REACTION, SKILL_SHOT, SKILL_PAUSE, SKILL_BURST, SKILL_THINK, SKILL_DAMAGE, SKILL_SEARCH, SKILL_COUNT };
enum { PRESET_COUNT = 4 };

// Live settings. The panel (render thread) writes them; game hooks read the floats each call.
typedef struct {
    int preset;
    float skill[SKILL_COUNT];
    float door_range, follow_scale;
    int log, language, panel_key;
    int head_aim; // aim at the target's head instead of the game's body point
    float give_up; // seconds without a shot before the partner drops its target, 0 = game rule
    int melee;     // melee.c: run in to melee staggered enemies, also for the campaign partner
    int ammo;      // ammo.c: refill a gun the partner has no rounds left for
} Settings;

extern Settings bb;
extern const float skill_presets[PRESET_COUNT][SKILL_COUNT];
extern const float skill_maximum[SKILL_COUNT];

BOOL read_value(const WCHAR *path, const WCHAR *section, const WCHAR *key, WCHAR value[32]);
float decimal_setting(const WCHAR *path, const WCHAR *section, const WCHAR *key,
                      float fallback, float minimum, float maximum);
BOOL patch_bytes(uintptr_t address, const void *expected, const void *replacement, SIZE_T size);
void log_text(const char *text);

void load_skill(const WCHAR *ini_path);
void install_skill(void);
BOOL install_aim(void); // aim.c
BOOL install_target(void); // target.c
BOOL install_melee(void);  // melee.c
void apply_melee(void);    // melee.c: B/C code patches follow bb.melee
BOOL melee_rush(BYTE *think, int *mode); // melee.c, from the combat move hook
void melee_seen(BYTE *think);           // melee.c: logs the game's own melee pick
void refill_ammo(const BYTE *manager);  // ammo.c, from the target drop check
void apply_skill(void);  // rewrites the scaled .data timers from bb.skill
void apply_follow(void); // door range and follow distances from bb
void save_settings(void);
BOOL install_panel(void); // panel.cpp

// Partner Raid Mode (rev1_raid_bot) only sets up the Raid partner's character and weapons; Battle Buddy drives its behaviour.
BOOL in_raid_mode(void);          // [[0x1169108]+0x24]+0x20 == 1, read live
void refresh_raid_mode(void);     // render thread: re-applies the skill .data every frame
extern volatile int raid_mode;    // last refresh_raid_mode() result, read by the panel
BOOL install_raid_kills(void);   // raid_kills.c: Raid partner kills count as the player's
BOOL partner_bot_loaded(void);    // compat.c: Partner Raid Mode is loaded in this process
unsigned short pad_buttons(void); // panel.cpp: XInput pad 0 buttons, 0 when unavailable

#ifdef __cplusplus
}
#endif
