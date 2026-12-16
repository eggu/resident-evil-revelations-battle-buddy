// Living next to Partner Raid Mode (rev1_raid_bot, a dinput8.dll / ASI that adds the offline Raid partner).
// - Battle Buddy settings win in Raid mode too: its reaction hook is skipped and its search range overwritten.
// - It hooks eight of the level-table calls Battle Buddy also hooks (reaction, column 0x1c). Its installer only
//   accepts the original `call 0x8c7a60`, so Battle Buddy waits for it and then chains through its hook.
#include "common.h"
#include <tlhelp32.h>

#define GAME_SYSTEM 0x1169108u // [+0x24]+0x20: 0 campaign, 1 Raid

volatile int raid_mode;

BOOL in_raid_mode(void)
{
    const BYTE *game = *(const BYTE *const *)GAME_SYSTEM;
    const BYTE *mode = game ? *(const BYTE *const *)(game + 0x24) : NULL;
    return mode && *(const int *)(mode + 0x20) == 1;
}

void refresh_raid_mode(void)
{
    int now = in_raid_mode();
    // ponytail: rewrites a dozen .data floats every frame so Partner Raid Mode's DetectNear/Far writes and restores never stick.
    apply_skill();
    if (now == raid_mode)
        return;
    raid_mode = now;
    log_text(now ? "Raid mode: Battle Buddy settings override Partner Raid Mode.\r\n" : "Raid mode left.\r\n");
}

// ---- Partner Raid Mode detection: a module in the game folder whose read-only data holds "rev1_raid_bot" ----
static BOOL has_marker(const BYTE *base)
{
    static const char marker[] = "rev1_raid_bot";
    const IMAGE_DOS_HEADER *dos = (const void *)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return FALSE;
    const IMAGE_NT_HEADERS32 *nt = (const void *)(base + dos->e_lfanew);
    const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    for (int s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++section) {
        DWORD flags = section->Characteristics;
        if (!(flags & IMAGE_SCN_CNT_INITIALIZED_DATA) || !(flags & IMAGE_SCN_MEM_READ) || (flags & IMAGE_SCN_MEM_WRITE))
            continue;
        const BYTE *data = base + section->VirtualAddress;
        DWORD size = section->Misc.VirtualSize;
        for (DWORD i = 0; i + sizeof marker - 1 <= size; ++i) {
            DWORD k = 0;
            while (k < sizeof marker - 1 && data[i + k] == (BYTE)marker[k])
                ++k;
            if (k == sizeof marker - 1)
                return TRUE;
        }
    }
    return FALSE;
}

static BOOL same_prefix(const WCHAR *path, const WCHAR *folder, DWORD length)
{
    for (DWORD i = 0; i < length; ++i) {
        WCHAR a = path[i], b = folder[i];
        if (a >= L'A' && a <= L'Z')
            a += 32;
        if (b >= L'A' && b <= L'Z')
            b += 32;
        if (a != b)
            return FALSE;
    }
    return TRUE;
}

static BOOL scan_modules(void)
{
    static uintptr_t seen[64];
    static int seen_count;
    WCHAR folder[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, folder, MAX_PATH);
    while (length && folder[length - 1] != L'\\')
        --length;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE)
        return FALSE;
    MODULEENTRY32W entry;
    ZeroMemory(&entry, sizeof entry);
    entry.dwSize = sizeof entry;
    BOOL found = FALSE;
    HMODULE self = NULL;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)(void *)scan_modules, &self);
    for (BOOL more = Module32FirstW(snapshot, &entry); more && !found; more = Module32NextW(snapshot, &entry)) {
        uintptr_t base = (uintptr_t)entry.modBaseAddr;
        // Only DLLs/ASIs from the game folder (and its subfolders), each looked at once.
        if (!length || (HMODULE)base == self || (HMODULE)base == GetModuleHandleW(NULL) ||
            !same_prefix(entry.szExePath, folder, length))
            continue;
        BOOL known = FALSE;
        for (int i = 0; i < seen_count; ++i)
            known |= seen[i] == base;
        if (known)
            continue;
        if (seen_count < 64)
            seen[seen_count++] = base;
        found = has_marker((const BYTE *)base);
    }
    CloseHandle(snapshot);
    return found;
}

BOOL partner_bot_loaded(void)
{
    static volatile LONG found, busy;
    static DWORD first_scan, last_scan;
    DWORD now = GetTickCount();
    // Render thread and the skill installer may both ask; one scans at a time, at most every 2 s, and only in the
    // first minute: Partner Raid Mode loads with the game (dinput8.dll or ASI), so a later miss stays a miss.
    BOOL scanning = !first_scan || now - first_scan < 60000;
    if (!found && scanning && (!last_scan || now - last_scan >= 2000) && !InterlockedExchange(&busy, 1)) {
        if (!first_scan)
            first_scan = now ? now : 1;
        last_scan = now ? now : 1;
        if (scan_modules()) {
            InterlockedExchange(&found, 1);
            log_text("Partner Raid Mode detected.\r\n");
        }
        InterlockedExchange(&busy, 0);
    }
    return found;
}
