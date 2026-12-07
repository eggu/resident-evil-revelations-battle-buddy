"""Every user-editable RaidSettings field is read from the INI, saved to it and shown in the F6 Raid tab."""
import re
from pathlib import Path

src = Path(__file__).resolve().parent.parent / 'src'
header = (src / 'common.h').read_text(encoding='utf-8')
struct = header[header.index('typedef struct {\n    int enabled'):header.index('} RaidSettings;')]
fields = re.findall(r'\b([a-z_]+)(?:\[[A-Z_0-9]+\])?\s*[,;]', re.sub(r'//.*', '', struct))
raid = (src / 'raid.c').read_text(encoding='utf-8')
load = raid[raid.index('void load_raid'):raid.index('static void put')]
save = raid[raid.index('void save_raid'):raid.index('// ---- Spawn')]
panel = (src / 'panel_raid.inc').read_text(encoding='utf-8')
missing = [(f, where) for f in fields for where, text in (('load', load), ('save', save), ('panel', panel))
           if not re.search(r'\b' + f + r'\b', text)]
assert len(fields) >= 27 and not missing, missing
keys_loaded = set(re.findall(r'L"(\w+)"', load)) - {'Raid'}
keys_saved = set(re.findall(r'L"(\w+)"', save)) - {'Raid'}
assert keys_loaded == keys_saved, keys_loaded ^ keys_saved
print(f'{len(fields)} Raid settings: loaded, saved and in the panel ({len(keys_saved)} INI keys)')
