// Pure Raid gear choices (no game memory), shared by raid_gear.c and tests/test_raid_pick.c.
#include "raid_pick.h"

// Weapons the reference mod offers as "others" (no parts), in its order; rocket launcher last.
const uint32_t raid_other_weapons[RAID_OTHER_WEAPON_COUNT] = {
    0x80051000, 0x80051010, 0x80051020, 0x80051030, 0x80051040, 0x80051050, 0x80051060, 0x80051100,
    0x80051110, 0x80051120, 0x80051200, 0x80051210, 0x80051220, 0x80051230, 0x80051250, 0x80051300,
    0x80051310, 0x80051320, 0x80051330, 0x80051400, 0x80051410, 0x80051420, 0x80051600};

int raid_is_weapon(uint32_t id) { return (id & 0xf00f0000u) == 0x80050000u; }

// AI firing tables know handgun (0x0000), 0x0100, 0x0200, 0x0300, 0x0400 and 0x0d00 classes.
int raid_has_fire_class(uint32_t id)
{
    uint32_t c = id & 0xf00f0f00u;
    return c == 0x80050000u || c == 0x80050100u || c == 0x80050200u || c == 0x80050300u || c == 0x80050400u ||
           c == 0x80050d00u;
}

uint32_t raid_pick_weapon(int choice, const uint32_t player[3], uint32_t game_weapon, int *parts_from)
{
    *parts_from = -1;
    if (choice >= RAID_WEAPON_YOURS && choice < RAID_WEAPON_YOURS + 3) {
        uint32_t id = player[choice - RAID_WEAPON_YOURS];
        if (!raid_is_weapon(id))
            return game_weapon;
        *parts_from = choice - RAID_WEAPON_YOURS;
        return id;
    }
    int other = choice - RAID_WEAPON_OTHERS;
    return other >= 0 && other < RAID_OTHER_WEAPON_COUNT ? raid_other_weapons[other] : game_weapon;
}

int raid_unit_shown(unsigned flags)
{
    unsigned state = flags & 7;
    return (state == 1 || state == 2) && (flags & 0xc00u) != 0;
}

int raid_screen_rule(int screens_known, int offline_solo, int characters, int pause_shown, int menu_shown, unsigned lobby_ms)
{
    if (!screens_known || !offline_solo || characters < 0)
        return RAID_RULE_NONE;
    if (characters)
        return pause_shown ? RAID_RULE_PAUSE : RAID_RULE_NONE;
    return !menu_shown && lobby_ms >= 1000 ? RAID_RULE_LOBBY : RAID_RULE_NONE;
}

int raid_rocket_policy(int live, int owner_kind, uint32_t weapon)
{
    return live && owner_kind == 2 && raid_is_weapon(weapon) && !raid_has_fire_class(weapon);
}
