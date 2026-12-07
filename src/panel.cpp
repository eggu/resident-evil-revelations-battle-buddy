// F6 settings panel drawn with Dear ImGui at sRender's Present call. Changes apply at once and save to the INI.
#include <windows.h>
#include <d3d9.h>
#include <dinput.h>
#include <xinput.h>
#include <cstdio>
#include <cstring>
#include "MinHook.h"
#include "common.h"
#include "raid_pick.h"
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static const char *tr(const char *en, const char *ko) { return bb.language ? ko : en; }

// ---- Input capture (same scheme as RERev Intel Map) ----
static volatile LONG panel = 0, mouseOnPanel = 1;
static volatile LONG quickMode;   // panel opened from a Raid screen: the compact partner editor
static volatile int contextScreen; // RAID_SCREEN_* of this frame (raid_screen.c)
static volatile LONG suppressEscape; // Esc that closed the quick editor stays hidden from the game until released
static volatile LONG padSuppress;    // pad buttons hidden from the game until released (chord, closing B)
static HWND gameWindow;
static WNDPROC oldWndProc;
static CRITICAL_SECTION guiLock;
static bool guiReady, guiAttempted;

static bool game_in_front() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}
static bool capturing() { return panel && gameWindow && game_in_front(); }
// The quick editor is driven by keyboard/pad, so it always holds the game's input while open.
static bool held_back() { return capturing() && (mouseOnPanel || quickMode); }

typedef HRESULT(WINAPI *StateFn)(IDirectInputDevice8A *, DWORD, LPVOID);
typedef HRESULT(WINAPI *DataFn)(IDirectInputDevice8A *, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
static StateFn originalState[2];
static DataFn originalData[2];
template <int I> static HRESULT WINAPI input_state(IDirectInputDevice8A *d, DWORD size, LPVOID data) {
    HRESULT hr = originalState[I](d, size, data);
    if (SUCCEEDED(hr) && data && held_back())
        memset(data, 0, size);
    else if (SUCCEEDED(hr) && data && I == 0 && size >= 256 && suppressEscape) {
        BYTE *keys = (BYTE *)data;
        if (keys[DIK_ESCAPE] & 0x80)
            keys[DIK_ESCAPE] = 0;
        else
            InterlockedExchange(&suppressEscape, 0);
    }
    return hr;
}
template <int I>
static HRESULT WINAPI input_data(IDirectInputDevice8A *d, DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags) {
    HRESULT hr = originalData[I](d, size, data, count, flags);
    if (SUCCEEDED(hr) && count && held_back())
        *count = 0;
    else if (SUCCEEDED(hr) && count && data && I == 0 && suppressEscape) {
        DWORD kept = 0;
        for (DWORD i = 0; i < *count; i++)
            if (data[i].dwOfs != DIK_ESCAPE)
                data[kept++] = data[i];
        *count = kept;
    }
    return hr;
}
// The game reads the pad through xinput1_3 XInputGetState: hidden while the panel is open, and the action
// button is hidden while the player holds it to revive the Raid partner. ImGui's own polling passes through.
typedef DWORD(WINAPI *XStateFn)(DWORD, XINPUT_STATE *);
static XStateFn originalXState, plainXState;
static __thread bool imguiPolling;
static DWORD WINAPI xinput_state(DWORD user, XINPUT_STATE *state) {
    DWORD result = originalXState(user, state);
    if (result == ERROR_SUCCESS && state && !imguiPolling) {
        WORD raw = state->Gamepad.wButtons;
        if (panel && game_in_front())
            memset(&state->Gamepad, 0, sizeof state->Gamepad);
        else {
            if (revive_holding)
                state->Gamepad.wButtons &= ~XINPUT_GAMEPAD_A;
            // On a Raid screen, Y pressed while Back is held belongs to the panel chord, not to the game.
            if (contextScreen != RAID_SCREEN_NONE && (raw & XINPUT_GAMEPAD_BACK))
                state->Gamepad.wButtons &= ~XINPUT_GAMEPAD_Y;
            LONG hidden = padSuppress & raw; // forget buttons once released
            InterlockedExchange(&padSuppress, hidden);
            state->Gamepad.wButtons &= ~(WORD)hidden;
        }
    }
    return result;
}
static void install_xinput() {
    HMODULE module = LoadLibraryA("xinput1_3.dll");
    void *target = module ? (void *)GetProcAddress(module, "XInputGetState") : nullptr;
    plainXState = (XStateFn)target;
    bool hooked = target && MH_CreateHook(target, (void *)xinput_state, (void **)&originalXState) == MH_OK &&
                  MH_EnableHook(target) == MH_OK;
    log_text(hooked ? "Pad capture ready.\r\n" : "Pad capture unavailable; the game also sees pad input while the panel is open.\r\n");
}
extern "C" unsigned short pad_buttons(void) {
    XStateFn read = originalXState ? originalXState : plainXState;
    XINPUT_STATE state{};
    return read && read(0, &state) == ERROR_SUCCESS ? state.Gamepad.wButtons : 0;
}

static bool install_input() {
    if (MH_Initialize() != MH_OK)
        return false;
    IDirectInput8A *di = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandle(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&di, nullptr)))
        return false;
    void *seenState = nullptr, *seenData = nullptr;
    bool okay = true;
    for (int i = 0; i < 2 && okay; i++) {
        IDirectInputDevice8A *device = nullptr;
        if (FAILED(di->CreateDevice(i ? GUID_SysMouse : GUID_SysKeyboard, &device, nullptr))) {
            okay = false;
            continue;
        }
        void **v = *(void ***)device;
        if (v[9] != seenState && (okay = MH_CreateHook(v[9], i ? (void *)input_state<1> : (void *)input_state<0>,
                                                      (void **)&originalState[i]) == MH_OK))
            MH_QueueEnableHook(seenState = v[9]);
        if (okay && v[10] != seenData && (okay = MH_CreateHook(v[10], i ? (void *)input_data<1> : (void *)input_data<0>,
                                                              (void **)&originalData[i]) == MH_OK))
            MH_QueueEnableHook(seenData = v[10]);
        device->Release();
    }
    di->Release();
    return okay && MH_ApplyQueued() == MH_OK;
}
static LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    if (capturing()) {
        EnterCriticalSection(&guiLock);
        ImGui_ImplWin32_WndProcHandler(window, msg, wp, lp);
        LeaveCriticalSection(&guiLock);
        bool mouse = msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST, keys = msg >= WM_KEYFIRST && msg <= WM_KEYLAST;
        if (mouseOnPanel && (mouse || keys || msg == WM_INPUT))
            return 0;
    }
    return CallWindowProc(oldWndProc, window, msg, wp, lp);
}
static void poll_panel_key() {
    static bool down;
    const WORD chord = XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_Y; // pad: hold Back and press Y
    bool now = (GetAsyncKeyState(bb.panel_key) & 0x8000) != 0 || (pad_buttons() & chord) == chord;
    if (now && !down && game_in_front()) {
        if (!panel) // on the Raid lobby or pause screen the key opens the partner editor first
            InterlockedExchange(&quickMode, contextScreen != RAID_SCREEN_NONE);
        if (contextScreen != RAID_SCREEN_NONE)
            InterlockedExchange(&padSuppress, pad_buttons() & chord);
        InterlockedExchange(&panel, !panel);
    }
    down = now;
}

// ---- Panel ----
static bool slider(const char *label, float *value, float minimum, float maximum, const char *format) {
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    return ImGui::SliderFloat(label, value, minimum, maximum, format, ImGuiSliderFlags_AlwaysClamp);
}
static void draw_raid(); // panel_raid.inc
static bool selectRaidTab; // quick editor -> full panel opens on the Raid tab
// Returns false when closed with its X.
static bool draw_panel() {
    Settings s = bb;
    bool open = true, changed = false;
    // Never larger than the screen: on small resolutions the page scrolls instead of being cut off.
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(screen.x < 700 ? 8.0f : 60.0f, screen.y < 700 ? 8.0f : 60.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(screen.x - 16, screen.y - 16));
    if (ImGui::Begin("RERev Battle Buddy", &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse) &&
        ImGui::BeginTabBar("pages")) {
      if (ImGui::BeginTabItem(tr("Partner", "파트너"))) {
        ImGui::SeparatorText(tr("Partner skill", "파트너 숙련도"));
        const char *presets[] = {tr("Original game", "원래 게임"), "Regular", "Veteran", "Professional", tr("Custom", "사용자 지정")};
        bool custom = memcmp(s.skill, skill_presets[s.preset], sizeof s.skill) != 0;
        int shown = custom ? PRESET_COUNT : s.preset;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
        if (ImGui::Combo(tr("Preset", "프리셋"), &shown, presets, PRESET_COUNT + 1) && shown < PRESET_COUNT) {
            s.preset = shown;
            memcpy(s.skill, skill_presets[shown], sizeof s.skill);
            changed = true;
        }
        ImGui::TextDisabled("%s", tr("Time values: 1 = original, lower = faster.", "시간 항목: 1 = 원래, 작을수록 빠름"));
        changed |= slider(tr("Reaction (first shot delay)", "반응 (첫 발까지)"), &s.skill[SKILL_REACTION], 0.1f, skill_maximum[SKILL_REACTION], "x%.2f");
        changed |= slider(tr("Time between shots", "발사 간격"), &s.skill[SKILL_SHOT], 0.1f, skill_maximum[SKILL_SHOT], "x%.2f");
        changed |= slider(tr("Pause between bursts", "연사 사이 휴식"), &s.skill[SKILL_PAUSE], 0.1f, skill_maximum[SKILL_PAUSE], "x%.2f");
        changed |= slider(tr("Shots per burst", "연사 발수"), &s.skill[SKILL_BURST], 0.1f, skill_maximum[SKILL_BURST], "x%.2f");
        changed |= slider(tr("Decision interval", "상황 판단 주기"), &s.skill[SKILL_THINK], 0.1f, skill_maximum[SKILL_THINK], "x%.2f");
        changed |= slider(tr("Partner damage", "파트너 피해량"), &s.skill[SKILL_DAMAGE], 0.0f, skill_maximum[SKILL_DAMAGE],
                          s.skill[SKILL_DAMAGE] > 0 ? "x%.2f" : tr("game (none)", "게임 기본 (없음)"));
        ImGui::TextDisabled("%s", tr("Damage: share of your weapon damage. 0 = game default.", "피해량: 같은 무기 피해 대비 배율. 0 = 게임 기본")); 

        bool head = s.head_aim != 0;
        if (ImGui::Checkbox(tr("Aim at the head", "머리 조준"), &head))
            s.head_aim = head, changed = true;
        ImGui::SeparatorText(tr("Following", "따라오기"));
        changed |= slider(tr("Door pass range", "문 함께 통과 거리"), &s.door_range, 180.0f, 3000.0f, "%.0f cm");
        ImGui::TextDisabled("%s", tr("Game default 180 cm.", "게임 기본값 180 cm"));
        changed |= slider(tr("Follow distance", "따라오는 거리"), &s.follow_scale, 0.2f, 2.0f, "x%.2f");

        ImGui::SeparatorText(tr("Settings", "설정"));
        bool log = s.log != 0;
        if (ImGui::Checkbox(tr("Log (for bug reports)", "로그 기록 (문제 제보용)"), &log))
            s.log = log, changed = true;
        const char *languages[] = {"English", "한국어"};
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
        changed |= ImGui::Combo(tr("Language", "언어"), &s.language, languages, 2);
        int key = s.panel_key - VK_F1;
        const char *keys[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
        if (ImGui::Combo(tr("Panel key", "설정창 키"), &key, keys, 12))
            s.panel_key = VK_F1 + key, changed = true;
        ImGui::TextDisabled("%s", tr("Pad: hold Back and press Y to open or close.", "패드: Back을 누른 채 Y로 열고 닫기"));
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Raid", nullptr, selectRaidTab ? ImGuiTabItemFlags_SetSelected : 0)) {
        draw_raid();
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
    static bool unsaved;
    if (changed) {
        bb = s;
        apply_skill();
        apply_follow();
        unsaved = true;
    }
    if (unsaved && !ImGui::IsAnyItemActive()) { // a slider saves once when released
        unsaved = false;
        save_settings();
    }
    ImGui::End();
    return open;
}

// ---- Rendering ----
// Under Wine the window can be larger than the back buffer; draw in back-buffer pixels so it is stretched like the game.
static void to_back_buffer(ImDrawData *data, float width, float height) {
    if (width <= 0 || height <= 0 || data->DisplaySize.x <= 0 || data->DisplaySize.y <= 0 ||
        (data->DisplaySize.x == width && data->DisplaySize.y == height))
        return;
    ImVec2 scale(width / data->DisplaySize.x, height / data->DisplaySize.y);
    for (ImDrawList *list : data->CmdLists)
        for (ImDrawVert &v : list->VtxBuffer)
            v.pos.x *= scale.x, v.pos.y *= scale.y;
    data->ScaleClipRects(scale);
    data->DisplaySize = ImVec2(width, height);
}
static void render(IDirect3DDevice9 *device) {
    IDirect3DSurface9 *back = nullptr, *target = nullptr, *depth = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
        return;
    D3DSURFACE_DESC desc;
    if (SUCCEEDED(back->GetDesc(&desc))) {
        to_back_buffer(ImGui::GetDrawData(), (float)desc.Width, (float)desc.Height);
        device->GetRenderTarget(0, &target);
        device->GetDepthStencilSurface(&depth);
        device->SetRenderTarget(0, back);
        device->SetDepthStencilSurface(nullptr);
        if (SUCCEEDED(device->BeginScene())) {
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            device->EndScene();
        }
        device->SetRenderTarget(0, target);
        device->SetDepthStencilSurface(depth);
        if (target)
            target->Release();
        if (depth)
            depth->Release();
    }
    back->Release();
}
static int draw_raid_quick(int screen, bool focus); // panel_quick.inc
static void draw_raid_hint(int screen);
// Closing the quick editor with B / Esc must not reach the game as a fresh press (it could leave the Raid menu).
static void close_panel() {
    if (quickMode) {
        InterlockedExchange(&padSuppress, pad_buttons());
        InterlockedExchange(&suppressEscape, (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0);
    }
    InterlockedExchange(&panel, 0);
}
static void draw_frame(IDirect3DDevice9 *device) {
    bool open = capturing();
    int screen = contextScreen;
    bool hint = !open && screen != RAID_SCREEN_NONE && gameWindow && game_in_front();
    if (!open && !hint)
        return;
    // ImGui runs on a clean FPU; the game's x87/SSE state is restored before returning.
    alignas(16) static unsigned char fpu[512];
    __asm__ volatile("fxsave %0\n\tfninit" : "=m"(fpu));
    ImGui::GetIO().MouseDrawCursor = open;
    ImGui_ImplDX9_NewFrame();
    imguiPolling = true;
    ImGui_ImplWin32_NewFrame();
    imguiPolling = false;
    ImGui::NewFrame();
    static bool wasOpen;
    if (!open) {
        draw_raid_hint(screen);
    } else if (quickMode) {
        int result = draw_raid_quick(screen, !wasOpen);
        if (result == 2)
            InterlockedExchange(&quickMode, 0), selectRaidTab = true;
        else if (result == 1)
            close_panel();
    } else {
        if (!draw_panel())
            close_panel();
        selectRaidTab = false;
    }
    wasOpen = open && panel;
    ImGui::Render();
    render(device);
    InterlockedExchange(&mouseOnPanel, open && ImGui::GetIO().WantCaptureMouse);
    __asm__ volatile("fxrstor %0" ::"m"(fpu));
}

#include "panel_raid.inc"
#include "panel_quick.inc"
#include "ko_glyphs.h"
static void load_font() {
    ImGuiIO &io = ImGui::GetIO();
    static const char *const fonts[] = {"malgun.ttf", "NanumGothic.ttf", "gulim.ttc"};
    char folder[MAX_PATH], path[MAX_PATH + 32];
    UINT len = GetWindowsDirectoryA(folder, sizeof folder);
    for (const char *name : fonts) {
        snprintf(path, sizeof path, "%s\\Fonts\\%s", folder, name);
        if (!len || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
            continue;
        ImFontConfig config;
        config.OversampleH = 1;
        if (io.Fonts->AddFontFromFileTTF(path, 32, &config, kKoGlyphs)) {
            io.FontGlobalScale = 0.5f;
            return;
        }
    }
    io.Fonts->AddFontDefault();
    log_text("No Korean font in the Windows Fonts folder; panel uses the default font.\r\n");
}

// ---- D3D9 ----
typedef HRESULT(WINAPI *ResetFn)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
static ResetFn originalReset;
static HRESULT WINAPI reset(IDirect3DDevice9 *device, D3DPRESENT_PARAMETERS *p) {
    EnterCriticalSection(&guiLock);
    if (guiReady)
        ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = originalReset(device, p);
    if (guiReady && SUCCEEDED(hr))
        ImGui_ImplDX9_CreateDeviceObjects();
    LeaveCriticalSection(&guiLock);
    return hr;
}
static bool replace_slot(void **slot, void *expected, void *next) {
    DWORD old, ignored;
    if (!VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old))
        return false;
    bool okay = InterlockedCompareExchangePointer(slot, next, expected) == expected;
    VirtualProtect(slot, sizeof(void *), old, &ignored);
    return okay;
}
static void init_gui(IDirect3DDevice9 *device) {
    guiAttempted = true;
    D3DDEVICE_CREATION_PARAMETERS p{};
    if (FAILED(device->GetCreationParameters(&p)) || !p.hFocusWindow)
        return log_text("No game window from the D3D9 device; panel disabled.\r\n");
    void **table = *(void ***)device;
    originalReset = (ResetFn)table[16];
    if (!replace_slot(&table[16], (void *)originalReset, (void *)reset))
        return log_text("D3D9 Reset chain failed; panel disabled.\r\n");
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    load_font();
    gameWindow = p.hFocusWindow;
    if (!ImGui_ImplWin32_Init(gameWindow) || !ImGui_ImplDX9_Init(device))
        return log_text("ImGui initialization failed.\r\n");
    oldWndProc = (WNDPROC)SetWindowLongPtr(gameWindow, GWLP_WNDPROC, (LONG_PTR)window_proc);
    guiReady = oldWndProc != nullptr;
    log_text(install_input() ? "DirectInput capture ready.\r\n" : "DirectInput capture unavailable.\r\n");
    install_xinput();
}

// sRender calls Present through `mov ecx,[eax]; mov edx,[ecx+0x44]; ... call edx` at 0xb6c2ce. Each RERev mod replaces
// the first five bytes with `mov edx, own_present` and calls whatever was there before, so load order does not matter.
typedef HRESULT(WINAPI *PresentFn)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
static PresentFn nextPresent; // another mod's Present chained before us, or null for the device's own
static HRESULT WINAPI present(IDirect3DDevice9 *device, const RECT *src, const RECT *dst, HWND window, const RGNDATA *dirty) {
    EnterCriticalSection(&guiLock);
    if (!guiAttempted)
        init_gui(device);
    raid_poll();
    InterlockedIncrement(&raid_screen_frame);
    contextScreen = raid_screen();
    if (guiReady) {
        poll_panel_key();
        draw_frame(device);
    }
    LeaveCriticalSection(&guiLock);
    return nextPresent ? nextPresent(device, src, dst, window, dirty) : device->Present(src, dst, window, dirty);
}

extern "C" BOOL install_panel(void) {
    InitializeCriticalSection(&guiLock);
    BYTE *site = (BYTE *)0xb6c2ce;
    static const BYTE original[] = {0x8b, 0x08, 0x8b, 0x51, 0x44};
    BYTE patch[5] = {0xba};
    const uintptr_t target = (uintptr_t)present;
    memcpy(patch + 1, &target, sizeof target);
    if (site[0] == 0xba)
        memcpy(&nextPresent, site + 1, sizeof nextPresent);
    else if (memcmp(site, original, sizeof original))
        return FALSE;
    return patch_bytes((uintptr_t)site, site[0] == 0xba ? (const void *)site : (const void *)original, patch, sizeof patch);
}
