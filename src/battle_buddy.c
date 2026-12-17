// RERev Battle Buddy: partner follow, door and skill fixes for Steam build 13298487.
#include "common.h"
#include <stdio.h>
#include <wchar.h>

// uDoor2pBase door state: the partner passes with the player only within mNpcNearRange (+0x101c, 180).
#define DOOR_RANGE_SITE 0x631b38u
// cNpcThinkCommon follow distance getters (vtable slots 32/33) read these .data constants.
static const uintptr_t follow_data[] = {0x112a584, 0x112a58c, 0x112a590};
static const float follow_original[] = {275.0f, 375.0f, 500.0f};
static BOOL follow_ready;

Settings bb = {2, {0}, 1000.0f, 0.7f, 1, 0, VK_F6, 1, 4.0f, 1, 1};
float door_range = 1000.0f; // read by door_range_stub; mirrors bb.door_range
static WCHAR ini_path[MAX_PATH];
static HANDLE log_file = INVALID_HANDLE_VALUE;

// -nostdlib build: tiny byte helpers instead of the CRT.
static void copy_bytes(void *to, const void *from, SIZE_T size)
{
    for (SIZE_T i = 0; i < size; ++i)
        ((BYTE *)to)[i] = ((const BYTE *)from)[i];
}

static BOOL same_bytes(const void *a, const void *b, SIZE_T size)
{
    for (SIZE_T i = 0; i < size; ++i)
        if (((const BYTE *)a)[i] != ((const BYTE *)b)[i])
            return FALSE;
    return TRUE;
}

BOOL read_value(const WCHAR *path, const WCHAR *section, const WCHAR *key, WCHAR value[32])
{
    DWORD length = GetPrivateProfileStringW(section, key, L"", value, 32, path);
    return length && length < 31;
}

float decimal_setting(const WCHAR *path, const WCHAR *section, const WCHAR *key,
                             float fallback, float minimum, float maximum)
{
    WCHAR value[32];
    if (!read_value(path, section, key, value))
        return fallback;
    const WCHAR *digit = value;
    float number = 0.0f;
    for (; *digit >= L'0' && *digit <= L'9'; ++digit) {
        number = number * 10.0f + (float)(*digit - L'0');
        if (number > maximum)
            return fallback;
    }
    if (*digit == L'.') {
        float place = 0.1f;
        for (++digit; *digit >= L'0' && *digit <= L'9'; ++digit, place *= 0.1f)
            number += (float)(*digit - L'0') * place;
    }
    return !*digit && number >= minimum && number <= maximum ? number : fallback;
}

static void settings_path(HINSTANCE module, const WCHAR *name, WCHAR path[MAX_PATH])
{
    DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
    if (length >= MAX_PATH)
        length = 0;
    while (length && path[length - 1] != L'\\')
        --length;
    SIZE_T size = (lstrlenW(name) + 1) * sizeof *name;
    if (!length || length + size / sizeof *name > MAX_PATH)
        path[0] = L'\0';
    else
        copy_bytes(path + length, name, size);
}

static void load_settings(HINSTANCE module)
{
    WCHAR value[32];
    settings_path(module, L"RERev.BattleBuddy.ini", ini_path);
    bb.door_range = decimal_setting(ini_path, L"Follow", L"DoorRange", 1000.0f, 0.0f, 10000.0f);
    bb.follow_scale = decimal_setting(ini_path, L"Follow", L"FollowScale", 0.7f, 0.2f, 2.0f);
    bb.log = !read_value(ini_path, L"Debug", L"Log", value) || value[0] != L'0';
    bb.language = read_value(ini_path, L"Panel", L"Language", value) && value[0] == L'k';
    int key = (int)decimal_setting(ini_path, L"Panel", L"Key", 6.0f, 1.0f, 12.0f);
    bb.panel_key = VK_F1 + key - 1;
    bb.head_aim = !read_value(ini_path, L"Skill", L"HeadAim", value) || value[0] != L'0';
    bb.give_up = decimal_setting(ini_path, L"Skill", L"GiveUp", 4.0f, 0.0f, 10.0f);
    bb.melee = !read_value(ini_path, L"Skill", L"Melee", value) || value[0] != L'0';
    bb.ammo = !read_value(ini_path, L"Skill", L"Ammo", value) || value[0] != L'0';
    load_skill(ini_path);
}

static void write_number(const WCHAR *section, const WCHAR *key, float value, const WCHAR *format)
{
    WCHAR text[32];
    swprintf(text, 32, format, value);
    WritePrivateProfileStringW(section, key, text, ini_path);
}

void save_settings(void)
{
    static const WCHAR *const skill_keys[SKILL_COUNT] = {L"Reaction", L"ShotInterval", L"BurstPause", L"BurstSize", L"ThinkInterval", L"Damage", L"SearchRange"};
    if (!ini_path[0])
        return;
    write_number(L"Skill", L"Preset", (float)bb.preset, L"%.0f");
    for (int i = 0; i < SKILL_COUNT; ++i)
        write_number(L"Skill", skill_keys[i], bb.skill[i], L"%.2f");
    write_number(L"Skill", L"HeadAim", (float)bb.head_aim, L"%.0f");
    write_number(L"Skill", L"GiveUp", bb.give_up, L"%.1f");
    write_number(L"Skill", L"Melee", (float)bb.melee, L"%.0f");
    write_number(L"Skill", L"Ammo", (float)bb.ammo, L"%.0f");
    write_number(L"Follow", L"DoorRange", bb.door_range, L"%.0f");
    write_number(L"Follow", L"FollowScale", bb.follow_scale, L"%.2f");
    write_number(L"Debug", L"Log", (float)bb.log, L"%.0f");
    WritePrivateProfileStringW(L"Panel", L"Language", bb.language ? L"ko" : L"en", ini_path);
    write_number(L"Panel", L"Key", (float)(bb.panel_key - VK_F1 + 1), L"%.0f");
}

void log_text(const char *text)
{
    DWORD written;
    OutputDebugStringA(text);
    if (log_file != INVALID_HANDLE_VALUE)
        WriteFile(log_file, text, (DWORD)lstrlenA(text), &written, NULL);
}

static BOOL supported_image(void)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    if (base != (BYTE *)0x00400000)
        return FALSE;
    const IMAGE_DOS_HEADER *dos = (const void *)base;
    const IMAGE_NT_HEADERS32 *pe = (const void *)(base + dos->e_lfanew);
    return pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
           pe->FileHeader.TimeDateStamp == 0x65a78e7e &&
           pe->OptionalHeader.SizeOfImage == 0x00e1a000;
}

BOOL patch_bytes(uintptr_t address, const void *expected, const void *replacement, SIZE_T size)
{
    BYTE *site = (BYTE *)address;
    if (!same_bytes(site, expected, size))
        return FALSE;
    DWORD old, unused;
    if (!VirtualProtect(site, size, PAGE_EXECUTE_READWRITE, &old))
        return FALSE;
    copy_bytes(site, replacement, size);
    FlushInstructionCache(GetCurrentProcess(), site, size);
    VirtualProtect(site, size, old, &unused);
    return TRUE;
}

static float distance_cm(const BYTE *a, const BYTE *b)
{
    const float *pa = (const float *)(a + 0x40), *pb = (const float *)(b + 0x40);
    float dx = pa[0] - pb[0], dy = pa[1] - pb[1], dz = pa[2] - pb[2];
    float squared = dx * dx + dy * dy + dz * dz, root = squared;
    // ponytail: few Newton steps avoid pulling in libm for a log-only value.
    for (int i = 0; i < 12 && root > 0.0f; ++i)
        root = 0.5f * (root + squared / root);
    return root;
}

void __cdecl log_door_check(const BYTE *player, const BYTE *partner)
{
    if (!bb.log || log_file == INVALID_HANDLE_VALUE)
        return;
    // The door state polls this every frame; keep one line per second or per result change.
    static DWORD last_tick;
    static BOOL last_with_player = -1;
    float distance = distance_cm(player, partner);
    BOOL with_player = distance <= door_range;
    DWORD now = GetTickCount();
    if (with_player == last_with_player && now - last_tick < 1000)
        return;
    last_tick = now;
    last_with_player = with_player;
    char line[96];
    wsprintfA(line, "%lu,door,%d,%d,%s\r\n", now, (int)distance, (int)door_range,
              with_player ? "with_player" : "left_behind");
    log_text(line);
}

// Replaces `movss xmm3, [esi+0x101c]` at 0x631b38. eax = player, ebx = partner, xmm0-2 = live deltas.
__attribute__((naked)) static void door_range_stub(void)
{
    __asm__(
        "pushal\n\t"
        "sub $48, %esp\n\t"
        "movups %xmm0, (%esp)\n\t"
        "movups %xmm1, 16(%esp)\n\t"
        "movups %xmm2, 32(%esp)\n\t"
        "push %ebx\n\t"
        "push %eax\n\t"
        "call _log_door_check\n\t"
        "add $8, %esp\n\t"
        "movups (%esp), %xmm0\n\t"
        "movups 16(%esp), %xmm1\n\t"
        "movups 32(%esp), %xmm2\n\t"
        "add $48, %esp\n\t"
        "popal\n\t"
        // Load after the C call: it clobbers xmm3, and a garbage range kept the door state waiting.
        "movss _door_range, %xmm3\n\t"
        "push $0x631b40\n\t"
        "ret\n\t");
}

static BOOL install_door_range(void)
{
    static const BYTE original[] = {0xf3, 0x0f, 0x10, 0x9e, 0x1c, 0x10, 0x00, 0x00};
    BYTE jump[8] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
    int32_t displacement = (int32_t)((uintptr_t)door_range_stub - (DOOR_RANGE_SITE + 5));
    copy_bytes(jump + 1, &displacement, sizeof displacement);
    return patch_bytes(DOOR_RANGE_SITE, original, jump, sizeof jump);
}

// Checks the original constants once; later changes from the panel rewrite them directly (.data is writable).
static BOOL install_follow(void)
{
    follow_ready = TRUE;
    for (int i = 0; i < 3; ++i)
        follow_ready &= same_bytes((const void *)follow_data[i], &follow_original[i], sizeof(float));
    return follow_ready;
}

void apply_follow(void)
{
    door_range = bb.door_range;
    if (follow_ready)
        for (int i = 0; i < 3; ++i)
            *(volatile float *)follow_data[i] = follow_original[i] * bb.follow_scale;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(module);
    load_settings(module);
    log_file = CreateFileW(L"RERev.BattleBuddy.log", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    log_text("RERev Battle Buddy " BB_VERSION "\r\n");
    if (!supported_image()) {
        log_text("Unsupported executable.\r\n");
        return TRUE;
    }
    log_text(install_door_range() ? "Door follow range enabled.\r\n" : "Door range patch conflict.\r\n");
    log_text(install_follow() ? "Follow distance scale enabled.\r\n" : "Follow distance patch conflict.\r\n");
    apply_follow();
    install_skill();
    log_text(install_aim() ? "Head aim hook enabled.\r\n" : "Head aim patch conflict.\r\n");
    log_text(install_target() ? "Target give-up enabled.\r\n" : "Target give-up patch conflict.\r\n");
    log_text(install_melee() ? "Partner melee enabled.\r\n" : "Partner melee patch conflict.\r\n");
    log_text(install_raid_kills() ? "Raid partner kill credit enabled.\r\n" : "Raid kill credit patch conflict.\r\n");
    log_text(install_panel() ? "Settings panel ready.\r\n" : "Present hook conflict; settings panel disabled.\r\n");
    log_text("tick_ms,event,distance_cm,range_cm,result\r\n");
    return TRUE;
}
