// Raid screen hint and quick partner editor (included by panel.cpp after panel_raid.inc).
// Shown only on the offline solo Raid lobby or pause screen (raid_screen.c); nowhere else.

static const char *open_keys() {
    static char text[32];
    snprintf(text, sizeof text, "F%d / Back+Y", bb.panel_key - VK_F1 + 1);
    return text;
}

static void raid_summary(char *out, size_t size) {
    const RaidCharacter &c = raid_characters[raid.character];
    int costume = raid.costume < c.costumes ? raid.costume : 0;
    char level[32];
    if (raid.fixed_level)
        snprintf(level, sizeof level, "%s %d", tr("Lv", "레벨"), raid.level);
    else
        snprintf(level, sizeof level, "%s", tr("your level", "내 레벨"));
    snprintf(out, size, "%s (%s) - %s\n%s / %s / %s", raid_character_name(raid.character), raid_costume_name(c, costume), level,
             raid_weapon_name(raid.weapon[0]), raid_weapon_name(raid.weapon[1]), raid_weapon_name(raid.weapon[2]));
}

// Corner card; takes no input, so the game keeps every button and key.
static void draw_raid_hint(int screen) {
    ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x - 12, 12), ImGuiCond_Always, ImVec2(1, 0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(display.x * 0.6f, display.y * 0.4f));
    ImGui::SetNextWindowBgAlpha(0.8f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##raid_hint", nullptr, flags)) {
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%s", tr("Raid partner", "레이드 파트너"));
        if (!raid.enabled) {
            ImGui::TextUnformatted(tr("Off - you play alone.", "꺼짐 - 혼자 진행"));
            ImGui::Text("[%s] %s", open_keys(), tr("Add a partner", "파트너 추가"));
        } else {
            char summary[160];
            raid_summary(summary, sizeof summary);
            ImGui::TextUnformatted(summary);
            ImGui::Text("[%s] %s", open_keys(), tr("Edit partner", "파트너 편집"));
        }
        if (screen == RAID_SCREEN_PAUSE)
            ImGui::TextDisabled("%s", tr("Changes to the partner apply from the next stage.", "파트너 변경은 다음 스테이지부터 적용"));
    }
    ImGui::End();
}

// Returns 0 to stay open, 1 to close, 2 to switch to the full panel's Raid tab.
static int draw_raid_quick(int screen, bool focus) {
    ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(display.x - 16, display.y - 16));
    if (focus)
        ImGui::SetNextWindowFocus();
    bool open = true;
    int result = 0;
    if (ImGui::Begin(tr("Raid partner###raid_quick", "레이드 파트너###raid_quick"), &open,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
        RaidSettings r = raid;
        bool changed = false;
        ImGui::TextDisabled("%s", screen == RAID_SCREEN_PAUSE ? tr("Paused", "일시정지") : tr("Raid lobby", "레이드 대기 화면"));
        if (!r.enabled) {
            char label[64];
            snprintf(label, sizeof label, "%s (%s)", tr("Add a partner", "파트너 추가"), raid_character_name(r.character));
            if (ImGui::Button(label))
                r.enabled = 1, changed = true;
            if (focus)
                ImGui::SetItemDefaultFocus();
        } else {
            changed |= check(tr("Partner joins offline solo Raid", "오프라인 솔로 레이드에 파트너 동행"), &r.enabled);
            if (focus)
                ImGui::SetItemDefaultFocus();
        }
        if (r.enabled) {
            changed |= raid_character_controls(r);
            changed |= raid_weapon_controls(r);
        }
        when(screen == RAID_SCREEN_PAUSE ? "Applies from the next stage; this stage keeps its partner."
                                         : "Applies when you start the next stage.",
             screen == RAID_SCREEN_PAUSE ? "다음 스테이지부터 적용. 이번 스테이지의 파트너는 그대로"
                                         : "다음 스테이지를 시작할 때 적용");
        ImGui::Separator();
        if (ImGui::Button(tr("All Raid settings", "레이드 전체 설정")))
            result = 2;
        ImGui::SameLine();
        if (ImGui::Button(tr("Done", "완료")))
            result = 1;
        ImGui::TextDisabled("%s", tr("[B / Esc] back   [A / Enter] select", "[B / Esc] 뒤로   [A / Enter] 선택"));
        commit_raid(r, changed);
    }
    ImGui::End();
    // B / Esc leaves when no list is open (inside an open list it only closes the list).
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
        (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
        result = 1;
    return open ? result : 1;
}
