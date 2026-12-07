// Shared between the C game patches and the C++ settings panel.
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { SKILL_REACTION, SKILL_SHOT, SKILL_PAUSE, SKILL_BURST, SKILL_THINK, SKILL_DAMAGE, SKILL_COUNT };
enum { PRESET_COUNT = 4 };

// Live settings. The panel (render thread) writes them; game hooks read the floats each call.
typedef struct {
    int preset;
    float skill[SKILL_COUNT];
    float door_range, follow_scale;
    int log, language, panel_key;
    int head_aim; // aim at the target's head instead of the game's body point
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
void apply_skill(void);  // rewrites the scaled .data timers from bb.skill
void apply_follow(void); // door range and follow distances from bb
void save_settings(void);
BOOL install_panel(void); // panel.cpp

// Offline solo Raid partner (raid.c, raid_care.c). Combat values: Raid profile order of the reference mod.
enum { RAID_BURST, RAID_SHOT, RAID_PAUSE, RAID_REACTION, RAID_COMBAT_COUNT };
enum { RAID_PROFILE_COUNT = 4, RAID_CHARACTER_COUNT = 12 };
typedef struct {
    int enabled, character, costume, fixed_level, level;
    int profile; // 0-3 preset, RAID_PROFILE_COUNT = custom
    float combat[RAID_COMBAT_COUNT];
    float detect_near, detect_far; // cm, 0 = game value (500 / 1000)
    int targetable, voice, auto_escape, ignore_damage;
    int heal, heal_at, heal_amount, heal_items, heal_cooldown; // heal_items >= 99 = unlimited
    int revive, revive_health, revive_button, share_heal;
    float revive_range, revive_hold, share_range;
    int weapon[3];    // raid_pick.h choice per weapon slot
    int weapon_parts; // copy the parts of your weapons
} RaidSettings;
typedef struct {
    const char *name_en, *name_ko;
    uint32_t classes[3];
    int costumes; // classes in use
    const char *costume_en[3], *costume_ko[3];
} RaidCharacter;
extern RaidSettings raid;
extern const RaidCharacter raid_characters[RAID_CHARACTER_COUNT];
extern const float raid_profiles[RAID_PROFILE_COUNT][RAID_COMBAT_COUNT];
void load_raid(const WCHAR *ini_path);
void save_raid(const WCHAR *ini_path);
BOOL install_raid(void);         // spawn path; FALSE leaves every Raid site original
void install_raid_care(void);    // optional Raid features, each checked on its own
BOOL raid_stage_live(void);      // the current stage spawned our partner and is still offline solo Raid
void raid_settings_changed(void); // panel: re-apply instant Raid settings on the next game tick
void raid_poll(void);            // render thread: undo Raid-only toggles once the stage is no longer ours
void raid_stage_begin(BOOL partner); // raid.c -> raid_care.c at each stage create
void raid_stage_loading(BOOL partner); // raid.c -> raid_care.c when a stage load starts
void raid_tick(void);
void install_raid_gear(void);   // raid_gear.c
BOOL raid_offline_solo(void);   // Raid mode, offline PlayMode, no network session
enum { RAID_SCREEN_NONE, RAID_SCREEN_LOBBY, RAID_SCREEN_PAUSE };
void install_raid_screen(void); // raid_screen.c
int raid_screen(void);          // render thread, once per frame
extern volatile LONG raid_screen_frame;
void raid_gear_reset(void);            // raid_care.c, game thread
const float *raid_combat(void);  // Raid multipliers while live, else NULL
unsigned short pad_buttons(void); // panel.cpp: XInput pad 0 buttons, 0 when unavailable
extern volatile LONG revive_holding; // raid_care.c: hide the action button from the game while reviving

#ifdef __cplusplus
}
#endif
