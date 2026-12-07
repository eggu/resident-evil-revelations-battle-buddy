// Host test: cc -I src tests/test_raid_pick.c src/raid_pick.c -o /tmp/t && /tmp/t
#include <assert.h>
#include <stdio.h>
#include "raid_pick.h"

int main(void)
{
    const uint32_t mine[3] = {0x80051100, 0x80000000, 0x80051310};
    int parts;
    assert(raid_pick_weapon(RAID_WEAPON_DEFAULT, mine, 0x80051000, &parts) == 0x80051000 && parts == -1);
    assert(raid_pick_weapon(1, mine, 0x80051000, &parts) == 0x80051100 && parts == 0);
    assert(raid_pick_weapon(2, mine, 0x80051000, &parts) == 0x80051000 && parts == -1); // empty slot -> game weapon
    assert(raid_pick_weapon(3, mine, 0x80051000, &parts) == 0x80051310 && parts == 2);
    assert(raid_pick_weapon(RAID_WEAPON_OTHERS, mine, 0x80051000, &parts) == 0x80051000 && parts == -1);
    assert(raid_pick_weapon(RAID_WEAPON_OTHERS + 22, mine, 0, &parts) == 0x80051600 && parts == -1);
    assert(raid_pick_weapon(RAID_WEAPON_OTHERS + 23, mine, 7, &parts) == 7); // out of range -> game weapon
    assert(raid_pick_weapon(-1, mine, 7, &parts) == 7);
    // Rocket launcher has no AI firing class; known classes keep the game's tables.
    assert(!raid_has_fire_class(0x80051600) && raid_has_fire_class(0x80051100) && raid_has_fire_class(0x80051000));
    assert(raid_rocket_policy(1, 2, 0x80051600));
    assert(!raid_rocket_policy(0, 2, 0x80051600)); // stage not ours
    assert(!raid_rocket_policy(1, 1, 0x80051600)); // player, not the partner
    assert(!raid_rocket_policy(1, 2, 0x80051100)); // magnum keeps its own table
    assert(!raid_rocket_policy(1, 2, 0x80000000)); // no weapon
    // Unit flags read live (Raid stage, 2026-12-08): HUD uGUI_Guide shown; hidden pause, loading and telop units not.
    assert(raid_unit_shown(0xf6cb2) && raid_unit_shown(0x241f6cb2));
    assert(!raid_unit_shown(0x200f60b2) && !raid_unit_shown(0xf60ea) && !raid_unit_shown(0xf60b2));
    assert(!raid_unit_shown(0xf6cb3) && !raid_unit_shown(0xf6cb0)); // dead or unborn unit
    // Raid screen rule: nothing unless every screen class is known and the game is offline solo Raid.
    assert(raid_screen_rule(1, 1, 0, 0, 0, 1000) == RAID_RULE_LOBBY);
    assert(raid_screen_rule(1, 1, 0, 0, 0, 999) == RAID_RULE_NONE);   // lobby must hold for 1 s
    assert(raid_screen_rule(1, 1, 0, 0, 1, 5000) == RAID_RULE_NONE);  // character/stage select, bag, shop... open
    assert(raid_screen_rule(1, 1, 1, 1, 0, 0) == RAID_RULE_PAUSE);
    assert(raid_screen_rule(1, 1, 1, 0, 1, 5000) == RAID_RULE_NONE);  // in a stage, not paused
    assert(raid_screen_rule(0, 1, 0, 0, 0, 5000) == RAID_RULE_NONE);  // a class did not match or units unreadable: detector off
    assert(raid_screen_rule(1, 0, 0, 0, 0, 5000) == RAID_RULE_NONE);  // online or campaign
    assert(raid_screen_rule(1, 0, 1, 1, 0, 0) == RAID_RULE_NONE);
    assert(raid_screen_rule(1, 1, -1, 1, 0, 5000) == RAID_RULE_NONE); // character list unreadable
    puts("raid_pick ok");
    return 0;
}
