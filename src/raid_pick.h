#pragma once
#include <stdint.h>

enum { RAID_WEAPON_DEFAULT = 0, RAID_WEAPON_YOURS = 1, RAID_WEAPON_OTHERS = 4, RAID_OTHER_WEAPON_COUNT = 23 };
extern const uint32_t raid_other_weapons[RAID_OTHER_WEAPON_COUNT];
int raid_is_weapon(uint32_t id);
int raid_has_fire_class(uint32_t id);
// choice: 0 game weapon, 1-3 your equipped weapon 1-3 (with parts), 4+ raid_other_weapons. parts_from: 0-2 or -1.
uint32_t raid_pick_weapon(int choice, const uint32_t player[3], uint32_t game_weapon, int *parts_from);
// Magnum timing for a weapon the AI firing tables do not know, only for our live Raid partner (owner +0xe30 == 2).
int raid_rocket_policy(int live, int owner_kind, uint32_t weapon);
// Raid screen for the hint/editor: 0 none, 1 lobby, 2 pause. characters: 1 spawned, 0 none, -1 unknown.
// lobby_ms: how long the lobby conditions have held (the caller resets it whenever they break).
enum { RAID_RULE_NONE, RAID_RULE_LOBBY, RAID_RULE_PAUSE };
int raid_screen_rule(int screens_known, int offline_solo, int characters, int pause_shown, int menu_shown, unsigned lobby_ms);
// sUnit +0xc flags: a screen unit is shown when it is alive (state 1 or 2) and enabled (0xc00, cleared when the game
// hides a screen). The unit update loops (0x9b3e10, 0x9b4afd, 0x9b5144) call a unit's vtable +0x20/+0x28 only for
// state 2 with 0x400 set, so this matches the old "a vtable entry ran" test. +0x148 bit 0 is not used: it stays set on hidden uGUI_Telop and uGUI_NowLoadingHD units.
int raid_unit_shown(unsigned flags);
