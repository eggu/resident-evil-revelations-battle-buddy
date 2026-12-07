// Raid page of the F6 panel (included by panel.cpp). Every change saves at once; the note under each group says
// when the game picks it up.
static bool slider_int(const char *label, int *value, int minimum, int maximum, const char *format) {
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    return ImGui::SliderInt(label, value, minimum, maximum, format, ImGuiSliderFlags_AlwaysClamp);
}
static bool check(const char *label, int *value) {
    bool on = *value != 0;
    if (!ImGui::Checkbox(label, &on))
        return false;
    *value = on;
    return true;
}
static void when(const char *en, const char *ko) { ImGui::TextDisabled("%s", tr(en, ko)); }

static const char *raid_character_name(int i) { return bb.language ? raid_characters[i].name_ko : raid_characters[i].name_en; }
static const char *raid_costume_name(const RaidCharacter &c, int i) { return bb.language ? c.costume_ko[i] : c.costume_en[i]; }
static const char *const raid_other_names[RAID_OTHER_WEAPON_COUNT] = {
    "M92F", "Government", "PPK", "P99", "G18", "Pirate Pistol", "PC356", "Python", "L. Hawk", "Pala Rider", "MP5", "P90",
    "AUG", "G36", "High Roller", "Decoration", "M3", "Hydra", "Drake", "Remington", "PSG1", "Muramasa", "Rocket Launcher"};
static const char *raid_weapon_name(int choice) {
    static const char *const mine_en[] = {"Character default", "Your weapon 1", "Your weapon 2", "Your weapon 3"};
    static const char *const mine_ko[] = {"캐릭터 기본", "내 무기 1", "내 무기 2", "내 무기 3"};
    if (choice >= 0 && choice < RAID_WEAPON_OTHERS)
        return bb.language ? mine_ko[choice] : mine_en[choice];
    int other = choice - RAID_WEAPON_OTHERS;
    return other >= 0 && other < RAID_OTHER_WEAPON_COUNT ? raid_other_names[other] : "?";
}

// Character, costume and level (shared by the Raid tab and the quick editor on Raid screens).
static bool raid_character_controls(RaidSettings &r) {
    bool changed = false;
    ImGui::SeparatorText(tr("Character", "캐릭터"));
    const char *names[RAID_CHARACTER_COUNT];
    for (int i = 0; i < RAID_CHARACTER_COUNT; i++)
        names[i] = raid_character_name(i);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    if (ImGui::Combo(tr("Character", "캐릭터"), &r.character, names, RAID_CHARACTER_COUNT))
        r.costume = 0, changed = true;
    const RaidCharacter &c = raid_characters[r.character];
    const char *costumes[3];
    for (int i = 0; i < c.costumes; i++)
        costumes[i] = raid_costume_name(c, i);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    changed |= ImGui::Combo(tr("Costume", "의상"), &r.costume, costumes, c.costumes);
    int level_mode = r.fixed_level;
    changed |= ImGui::RadioButton(tr("Same as your level", "내 레벨과 같게"), &level_mode, 0);
    ImGui::SameLine();
    changed |= ImGui::RadioButton(tr("Fixed level", "고정 레벨"), &level_mode, 1);
    r.fixed_level = level_mode;
    if (r.fixed_level)
        changed |= slider_int(tr("Level", "레벨"), &r.level, 1, 50, "%d");
    when("Character, costume and level apply from the next stage load.", "캐릭터·의상·레벨은 다음 스테이지 로드부터 적용");

    return changed;
}

// Partner weapons 1-3 and parts.
static bool raid_weapon_controls(RaidSettings &r) {
    bool changed = false;
    ImGui::SeparatorText(tr("Weapons", "무기"));
    const char *weapons[RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT];
    for (int i = 0; i < RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT; i++)
        weapons[i] = raid_weapon_name(i);
    for (int slot = 0; slot < 3; slot++) {
        char label[32];
        snprintf(label, sizeof label, "%s %d", tr("Weapon", "무기"), slot + 1);
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
        changed |= ImGui::Combo(label, &r.weapon[slot], weapons, RAID_WEAPON_OTHERS + RAID_OTHER_WEAPON_COUNT, 10);
    }
    changed |= check(tr("Copy the parts of your weapons", "내 무기의 파츠도 복사"), &r.weapon_parts);
    when("Your weapons: the ones equipped in Raid slots 1-3, copied for this stage only (your items and save stay as they are). "
         "Others come without parts. Weapon level follows the partner's level. Applies from the next stage load.",
         "내 무기: 레이드 장비 1-3번을 이번 스테이지용으로 복사 (내 아이템·세이브는 그대로). 그 밖의 무기는 파츠 없음. "
         "무기 레벨은 파트너 레벨을 따름. 다음 스테이지 로드부터 적용");

    return changed;
}

// Applies at once and saves when no slider is being dragged (shared by every Raid editor).
static void commit_raid(const RaidSettings &r, bool changed) {
    static bool unsaved;
    if (changed) {
        raid = r;
        raid_settings_changed();
        unsaved = true;
    }
    if (unsaved && !ImGui::IsAnyItemActive()) {
        unsaved = false;
        save_settings();
    }
}

static void draw_raid() {
    RaidSettings r = raid;
    bool changed = false;
    changed |= check(tr("Partner in offline solo Raid", "오프라인 솔로 레이드에 파트너 동행"), &r.enabled);
    if (raid_stage_live())
        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "%s", tr("Partner active in this stage.", "이번 스테이지에 파트너 참가 중"));
    else
        when("Takes effect when the next Raid stage loads (or on retry). Online and the campaign stay unchanged.",
             "다음 레이드 스테이지 로드(또는 재시도)부터 적용. 온라인·캠페인은 바뀌지 않음");

    changed |= raid_character_controls(r);
    changed |= raid_weapon_controls(r);

    ImGui::SeparatorText(tr("Combat", "전투"));
    const char *profiles[] = {tr("Defensive", "방어적"), tr("Normal", "보통"), tr("Aggressive", "공격적"), tr("Maximum", "최대"),
                              tr("Custom", "사용자 지정")};
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    if (ImGui::Combo(tr("Profile", "프로필"), &r.profile, profiles, RAID_PROFILE_COUNT + 1) && r.profile < RAID_PROFILE_COUNT) {
        memcpy(r.combat, raid_profiles[r.profile], sizeof r.combat);
        changed = true;
    }
    bool tuned = false;
    tuned |= slider(tr("Shots per burst", "연사 발수"), &r.combat[RAID_BURST], 0.25f, 5.0f, "x%.2f");
    tuned |= slider(tr("Time between shots", "발사 간격"), &r.combat[RAID_SHOT], 0.1f, 3.0f, "x%.2f");
    tuned |= slider(tr("Pause after burst", "연사 후 휴식"), &r.combat[RAID_PAUSE], 0.1f, 3.0f, "x%.2f");
    tuned |= slider(tr("Reaction time", "반응 시간"), &r.combat[RAID_REACTION], 0.1f, 3.0f, "x%.2f");
    if (tuned)
        r.profile = RAID_PROFILE_COUNT, changed = true;
    changed |= slider(tr("Near detection", "근거리 탐지"), &r.detect_near, 0.0f, 5000.0f,
                      r.detect_near > 0 ? "%.0f cm" : tr("game (500 cm)", "게임 기본 (500 cm)"));
    changed |= slider(tr("Far detection", "원거리 탐지"), &r.detect_far, 0.0f, 10000.0f,
                      r.detect_far > 0 ? "%.0f cm" : tr("game (1000 cm)", "게임 기본 (1000 cm)"));
    when("In Raid these replace the Partner page's timing values. Applies right away.",
         "레이드에서는 파트너 탭의 시간 값 대신 사용. 즉시 적용");

    ImGui::SeparatorText(tr("Behavior", "행동"));
    changed |= check(tr("Enemies also target your partner", "적이 파트너도 공격"), &r.targetable);
    changed |= check(tr("Partner breaks free from grabs on its own", "파트너가 잡기에서 스스로 탈출"), &r.auto_escape);
    changed |= check(tr("Partner damage doesn't count as yours (results, No Damage)", "파트너 피해는 내 피해에서 제외 (결과·노 대미지)"),
                     &r.ignore_damage);
    when("Applies right away.", "즉시 적용");
    changed |= check(tr("Partner voice lines at stage start", "스테이지 시작 시 파트너 대사"), &r.voice);
    when("Voice: from the next stage start.", "대사: 다음 스테이지 시작부터");

    ImGui::SeparatorText(tr("Healing", "회복"));
    changed |= check(tr("Auto healing", "자동 회복"), &r.heal);
    if (r.heal) {
        changed |= slider_int(tr("Heal below", "회복 기준 체력"), &r.heal_at, 5, 95, "%d%%");
        changed |= slider_int(tr("Health per heal", "1회 회복량"), &r.heal_amount, 50, 5000, "%d");
        changed |= slider_int(tr("Heals per stage", "스테이지당 회복 횟수"), &r.heal_items, 0, 99,
                              r.heal_items >= 99 ? tr("unlimited", "무제한") : "%d");
        changed |= slider_int(tr("Time between heals", "회복 간격"), &r.heal_cooldown, 1, 120, "%d s");
    }
    changed |= check(tr("Your herbs also heal a nearby partner", "내 허브가 근처 파트너도 회복"), &r.share_heal);
    if (r.share_heal)
        changed |= slider(tr("Herb sharing range", "허브 공유 거리"), &r.share_range, 100.0f, 2000.0f, "%.0f cm");
    changed |= check(tr("Using a herb near the downed partner revives them", "쓰러진 파트너 근처에서 허브 사용 시 부활"), &r.revive);
    changed |= check(tr("Hold the action button to revive the downed partner", "액션 버튼을 누르고 있으면 부활"), &r.revive_button);
    if (r.revive_button)
        changed |= slider(tr("Hold time", "누르는 시간"), &r.revive_hold, 0.5f, 5.0f, "%.1f s");
    if (r.revive || r.revive_button) {
        changed |= slider(tr("Revive range", "부활 거리"), &r.revive_range, 100.0f, 2000.0f, "%.0f cm");
        changed |= slider_int(tr("Health after revive", "부활 후 체력"), &r.revive_health, 10, 100, "%d%%");
    }
    when("Applies right away; the heal count resets at each stage start.", "즉시 적용. 회복 횟수는 스테이지 시작마다 초기화");
    when("Not in this version: partner grenades.", "이번 버전에 없음: 파트너 수류탄");

    commit_raid(r, changed);
}
