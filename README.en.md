# RERev Battle Buddy

Tunes how the partner fights and follows you in Resident Evil Revelations (Steam PC, build 13298487).

[한국어](README.md)

- The partner goes through doors with you even when it is a little behind. The original game only takes it along within about 1.8 m.
- The partner stays closer to you.
- Pick a skill level to tune the partner's reaction, shot interval, burst length, decision interval, enemy search range and damage.
- The partner aims at the head of humanoid enemies.
- Instead of aiming forever at an enemy it cannot shoot, the partner moves to a spot that sees that enemy or switches to another one.
- The partner runs in to melee staggered enemies.
- A gun the partner has run out of ammo for gets a fresh magazine, so the partner keeps shooting.
- With Partner Raid Mode, the Raid partner's behaviour follows these settings too.

## Requirements

- Resident Evil Revelations, Steam PC version
- A 32-bit ASI loader in the game folder. If you use FusionFix, you already have one. Otherwise see [Installing an ASI loader](#installing-an-asi-loader).

## Installing an ASI loader

Skip this if the game folder (the folder with `rerev.exe`) already has `winmm.dll`.

1. Open the Ultimate ASI Loader releases page: https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases
2. From the latest release, download **`Ultimate-ASI-Loader.zip`** (the 32-bit file, without `_x64`).
3. Copy `dinput8.dll` from the archive into the game folder and rename it to **`winmm.dll`**. Other mods (for example Partner Raid Mode) may use `dinput8.dll` in the game folder, so `winmm.dll` is the safer name.

## Installation

1. Close the game.
2. In your Steam library, right-click Resident Evil Revelations and choose **Manage → Browse local files** to open the game folder.
3. Extract the `scripts` folder from the archive into the game folder. If asked to merge folders, choose **Yes**. `RERev.BattleBuddy.asi` and `RERev.BattleBuddy.ini` must end up in the `scripts` folder.
4. Start the game.

## Settings

Press **F6** in game to open or close the settings panel. Changes apply at once and are saved to `RERev.BattleBuddy.ini`. While the mouse is over the panel, game controls are paused. The panel language is English or Korean; Korean text needs the Malgun Gothic or NanumGothic font in Windows.

To edit the INI by hand, close the game first and use Notepad.

On a gamepad, hold **Back and press Y** to open or close the panel. While it is open, pad input does not reach the game.

| Setting | Default | Description |
|---|---|---|
| `[Skill] Preset` | `2` | Skill level. `0` original game, `1` Regular, `2` Veteran, `3` Professional |
| `[Skill] Reaction` | preset | Time before the first shot at an enemy, as a multiplier (0.1–2). Lower is faster |
| `[Skill] ShotInterval` | preset | Time between shots in a burst, as a multiplier (0.1–2) |
| `[Skill] BurstPause` | preset | Rest time between bursts, as a multiplier (0.1–2) |
| `[Skill] BurstSize` | preset | Shots per burst, as a multiplier (0.1–5). Higher fires longer bursts |
| `[Skill] ThinkInterval` | preset | How often the partner looks for enemies and checks its line of sight, as a multiplier (0.1–2) |
| `[Skill] SearchRange` | preset | Distance at which the partner spots enemies by itself, as a multiplier (0.5–4). The game default is within 10 m in clear sight. Higher finds and attacks distant enemies sooner |
| `[Skill] HeadAim` | `1` | `1` aims at the head of humanoid enemies. Enemies without a head point (animal types and others) use the game's own aim point |
| `[Skill] GiveUp` | `4` | If the partner cannot shoot its target, it moves when half of this time (seconds, 0–10) has passed: to a spot beside or ahead that sees the enemy when cover blocks the shot, or toward the enemy when it is out of range. The game's own pauses between bursts are not counted. If it still cannot shoot when the full time is up, it gives up and picks another enemy. While moving it never goes more than 7.5 m from you. An enemy it gave up on is not picked again for 4 seconds, unless it is the only enemy in sight. `0` keeps the game rule (keep aiming until the enemy dies or moves away) |
| `[Skill] Melee` | `1` | `1`: when the partner's target is staggered and open to a melee attack within 8 m, the partner runs in and melees it, even when you are close by. The original game never lets the campaign partner melee, and some campaign partners may still not perform it. `0` keeps the game rule |
| `[Skill] Ammo` | `1` | `1`: when a partner's gun has no rounds left, neither loaded nor in its bag, it gets a full magazine. The Raid partner cannot pick up ammo, so without this it stops shooting once it runs dry. `0` keeps the game rule |
| `[Skill] Damage` | preset | Partner shot damage as a share of the damage you deal with the same weapon (0–2). `0` is the game default: in the original game the partner's shots stagger enemies but barely hurt them |
| `[Follow] DoorRange` | `1000` | Distance (cm, 0–10000) within which the partner goes through a door with you. Game default 180 |
| `[Follow] FollowScale` | `0.7` | Multiplier for the partner's follow distances (0.2–2). `1` is the original; lower stays closer |
| `[Panel] Key` | `6` | Settings panel key, the number of F1–F12 |
| `[Panel] Language` | `en` | Panel language (`en`, `ko`) |
| `[Debug] Log` | `1` | `1` writes door checks and partner firing table values to `RERev.BattleBuddy.log` |

## Raid mode and Partner Raid Mode

The Raid partner's behaviour follows Battle Buddy too: skill, search range, head aim, giving up on unhittable enemies, ammo refill, door range and follow distance all apply. Partner Raid Mode's firing multipliers (`BurstMultiplier`, `ShotIntervalMultiplier`, `BurstPauseMultiplier`, `ReactionMultiplier`) and search range (`DetectNear`, `DetectFar`) are not used. `Damage` applies to the Raid partner as well; the Raid partner already deals full weapon damage, so values below 1 make it weaker and `0` leaves it as it is.

To take an AI partner into Raid mode, install Partner Raid Mode (v2.0) as well. The Raid partner's character, level, weapons, healing and similar options are set in Partner Raid Mode (F8 / pad Y, `rev1_raid_bot.ini`). With Partner Raid Mode installed, open the Battle Buddy panel in Raid mode with the panel key only (F6 by default). Pad Back+Y is off in Raid mode so it does not clash with Partner Raid Mode's Y.

Partner Raid Mode must be installed as `dinput8.dll` in the game folder. If another mod (for example RE:R Controller Fix) already uses `dinput8.dll`, you can keep both:

1. Close the game.
2. Move Controller Fix's `dinput8.dll` from the game folder into the `scripts` folder and rename it to `ControllerFix.asi`. Leave `ControllerFix.ini` in the game folder.
3. Copy Partner Raid Mode's `dinput8.dll` into the game folder.

This needs an ASI loader (such as `winmm.dll` in the game folder).

## Uninstall

Close the game and delete `RERev.BattleBuddy.asi` and `RERev.BattleBuddy.ini` from `scripts`. You can also delete `RERev.BattleBuddy.log` from `scripts`.

## Building

Install Python 3 and MinGW-w64 (`i686-w64-mingw32-gcc`, `i686-w64-mingw32-g++`), then run `./build.sh /path/to/rerev.exe`. Before building, `tools/check_sites.py` checks the original bytes at every patch site. The output goes to `build/`.
