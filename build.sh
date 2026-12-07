#!/bin/sh
set -eu
cd "$(dirname "$0")"
exe=${1:?Usage: ./build.sh /path/to/rerev.exe}
python3 tools/check_sites.py "$exe"
mkdir -p build/obj
# Hangul used by the panel, baked into the font (ImGui ranges: first, last, ..., 0).
python3 - <<'PY'
from pathlib import Path
text = ''.join(Path(f).read_text(encoding='utf-8') for f in ('src/panel.cpp', 'src/panel_raid.inc', 'src/raid.c', 'src/panel_quick.inc'))
glyphs = sorted({ord(c) for c in text if ord(c) > 0x7f})
Path('build/ko_glyphs.h').write_text('static const ImWchar kKoGlyphs[] = {0x20, 0x7e, ' + ''.join(f'{g:#x}, {g:#x}, ' for g in glyphs) + '0};\n')
PY
mini=vendor/minhook
imgui=vendor/imgui
objects=
for source in $mini/src/buffer.c $mini/src/hook.c $mini/src/trampoline.c $mini/src/hde/hde32.c src/battle_buddy.c src/skill.c src/aim.c src/raid.c src/raid_care.c src/raid_gear.c src/raid_pick.c src/raid_screen.c; do
    object=build/obj/$(basename "$source" .c).o
    i686-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra -msse2 -mfpmath=sse -I$mini/include -c "$source" -o "$object"
    objects="$objects $object"
done
# shellcheck disable=SC2086
i686-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -mstackrealign -msse2 -mfpmath=sse \
    -shared -static -s -Wl,--no-insert-timestamp -I$imgui -I$imgui/backends -I$mini/include -Isrc -Ibuild \
    -o build/RERev.BattleBuddy.asi src/panel.cpp \
    $imgui/imgui.cpp $imgui/imgui_draw.cpp $imgui/imgui_tables.cpp $imgui/imgui_widgets.cpp \
    $imgui/backends/imgui_impl_dx9.cpp $imgui/backends/imgui_impl_win32.cpp $objects \
    -ld3d9 -ldinput8 -ldxguid -ldwmapi -limm32 -lgdi32
