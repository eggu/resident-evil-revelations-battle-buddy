# RERev Battle Buddy

Resident Evil Revelations(Steam PC, 빌드 13298487)에서 파트너의 전투와 따라오기 설정을 조정합니다.

[English](README.en.md)

- 플레이어가 문을 열 때 파트너가 조금 떨어져 있어도 같이 문을 통과합니다. 원래 게임은 약 1.8m 안에 있을 때만 데려갑니다.
- 파트너가 플레이어와 유지하는 거리를 줄입니다.
- 숙련도를 골라 파트너의 반응, 사격 간격, 연사 길이, 상황 판단 주기, 적 탐지 거리와 피해량을 조정합니다.
- 사람형 적은 머리를 조준합니다.
- 쏠 수 없는 적만 계속 겨누지 않고, 그 적이 보이는 자리로 옮기거나 다른 적으로 바꿉니다.
- 경직된 적에게 달려가 체술을 씁니다.
- 탄이 다 떨어진 총은 탄창을 다시 채워, 파트너가 사격을 멈추지 않습니다.
- Partner Raid Mode와 함께 쓰면 레이드 파트너의 행동에도 적용됩니다.

## 필요한 것

- Resident Evil Revelations Steam PC판
- 게임 폴더의 32비트 ASI 로더. FusionFix를 쓰고 있다면 이미 있습니다. 없다면 [ASI 로더 설치](#asi-로더-설치)를 보세요.

## ASI 로더 설치

게임 폴더(`rerev.exe`가 있는 폴더)에 `winmm.dll`이 이미 있다면 건너뛰세요.

1. Ultimate ASI Loader 배포 페이지를 엽니다: https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases
2. 최신 릴리스에서 **`Ultimate-ASI-Loader.zip`**(32비트용, `_x64`가 붙지 않은 파일)을 내려받습니다.
3. 압축 파일 안의 `dinput8.dll`을 게임 폴더에 복사하고 이름을 **`winmm.dll`**로 바꿉니다. 게임 폴더의 `dinput8.dll`은 다른 모드(예: Partner Raid Mode)가 쓰는 경우가 있어 `winmm.dll` 이름을 권장합니다.

## 설치

1. 게임을 종료합니다.
2. Steam 라이브러리에서 Resident Evil Revelations를 우클릭하고 **관리 → 로컬 파일 보기**를 선택합니다.
3. 압축 파일의 `scripts` 폴더를 게임 폴더에 풀어 넣습니다. 폴더를 합칠지 물으면 **예**를 고릅니다. `RERev.BattleBuddy.asi`와 `RERev.BattleBuddy.ini`가 `scripts` 폴더 안에 있어야 합니다.
4. 게임을 실행합니다.

## 설정

게임에서 **F6**을 누르면 설정창이 열리고 닫힙니다. 바꾼 값은 바로 적용되고 `RERev.BattleBuddy.ini`에 저장됩니다. 마우스가 설정창 위에 있는 동안에는 게임 조작이 멈춥니다. 설정창 언어는 English / 한국어 중에 고르며, 한국어 표시에는 Windows의 맑은 고딕이나 나눔고딕이 필요합니다.

INI를 직접 고칠 때는 게임을 종료한 상태에서 메모장으로 편집합니다.

게임패드에서는 **Back을 누른 채 Y**를 눌러 설정창을 열고 닫으며, 설정창이 열려 있는 동안 패드 입력은 게임에 전달되지 않습니다.

| 항목 | 기본값 | 설명 |
|---|---|---|
| `[Skill] Preset` | `2` | 숙련도. `0` 원래 게임, `1` Regular, `2` Veteran, `3` Professional |
| `[Skill] Reaction` | 프리셋 | 적을 보고 첫 발을 쏘기까지의 시간 배율(0.1–2). 작을수록 빠름 |
| `[Skill] ShotInterval` | 프리셋 | 연사 중 발과 발 사이 시간 배율(0.1–2) |
| `[Skill] BurstPause` | 프리셋 | 연사와 연사 사이 쉬는 시간 배율(0.1–2) |
| `[Skill] BurstSize` | 프리셋 | 한 번에 쏘는 발수 배율(0.1–5). 클수록 길게 쏨 |
| `[Skill] ThinkInterval` | 프리셋 | 주변 적 탐색, 시야 확인 등 상황 판단 주기 배율(0.1–2) |
| `[Skill] SearchRange` | 프리셋 | 파트너가 스스로 적을 발견하는 거리 배율(0.5–4). 게임 기본은 시야가 트인 10 m 이내. 클수록 멀리 있는 적도 먼저 찾아 공격합니다 |
| `[Skill] HeadAim` | `1` | `1`이면 사람형 적의 머리를 조준합니다. 머리를 찾지 못하는 적(동물형 등)은 게임 기본 조준점을 씁니다 |
| `[Skill] GiveUp` | `4` | 조준한 적을 쏘지 못하면 이 시간(초, 0–10)의 절반이 지났을 때 움직입니다. 사선이 가려졌으면 옆이나 앞쪽에서 그 적이 보이는 자리로, 사거리 밖이면 그 적 쪽으로 갑니다. 게임이 일부러 쉬는 연사 사이 시간은 세지 않습니다. 이 시간이 다 지나도 못 쏘면 포기하고 다른 적을 고릅니다. 움직이는 동안에도 플레이어에게서 7.5 m 넘게 떨어지지 않습니다. 포기한 적은 4초 동안 다시 고르지 않습니다. 다만 그 사이 보이는 적이 그 적뿐이면 다시 상대합니다. `0`은 게임 기본(적이 죽거나 멀어질 때까지 계속 조준) |
| `[Skill] Melee` | `1` | `1`이면 조준한 적이 체술을 넣을 수 있는 상태(경직)가 되었을 때 8 m 안이면 달려가 체술을 씁니다. 플레이어가 가까이 있어도 양보하지 않습니다. 원래 게임은 캠페인 파트너에게 체술을 허용하지 않으며, 캠페인 파트너의 체술은 캐릭터에 따라 나오지 않을 수 있습니다. `0`은 게임 규칙 |
| `[Skill] Ammo` | `1` | `1`이면 파트너의 총에 장전된 탄과 가방의 예비탄이 모두 떨어졌을 때 탄창 하나를 채웁니다. 레이드 파트너는 탄을 주울 수 없어서, 이 설정이 없으면 탄을 다 쓴 뒤 사격을 멈춥니다. `0`은 게임 규칙 |
| `[Skill] Damage` | 프리셋 | 파트너 사격 피해량. 같은 무기로 플레이어가 주는 피해 대비 배율(0–2). `0`은 게임 기본으로, 원래 게임의 파트너 사격은 적을 경직시킬 뿐 거의 피해를 주지 않습니다 |
| `[Follow] DoorRange` | `1000` | 파트너가 문을 함께 통과하는 거리(cm, 0–10000). 게임 기본값은 180 |
| `[Follow] FollowScale` | `0.7` | 파트너 추종 거리 배율(0.2–2). `1`은 원래대로, 작을수록 가까이 붙습니다 |
| `[Panel] Key` | `6` | 설정창 키 F1–F12의 번호 |
| `[Panel] Language` | `en` | 설정창 언어(`en`, `ko`) |
| `[Debug] Log` | `1` | `1`이면 문 판정과 파트너 사격 테이블 값을 `RERev.BattleBuddy.log`에 기록 |

## 레이드 모드와 Partner Raid Mode

레이드 파트너의 행동도 Battle Buddy 설정을 따릅니다. 숙련도, 탐지 거리, 머리 조준, 못 맞히는 적 포기, 탄약 보충, 문 통과 거리, 따라오는 거리가 모두 적용됩니다. Partner Raid Mode의 사격 배율(`BurstMultiplier`, `ShotIntervalMultiplier`, `BurstPauseMultiplier`, `ReactionMultiplier`)과 탐지 거리(`DetectNear`, `DetectFar`)는 적용되지 않습니다. 피해량(`Damage`)도 레이드 파트너에 적용됩니다. 레이드 파트너는 원래 무기 피해를 그대로 주므로 1보다 낮으면 약해지고, 0이면 원래대로 둡니다.

레이드 모드에 AI 파트너를 데려가려면 Partner Raid Mode(v2.0)를 함께 설치하세요. 레이드 파트너의 캐릭터, 레벨, 무기, 회복 같은 설정은 Partner Raid Mode 쪽(F8 / 패드 Y, `rev1_raid_bot.ini`)에서 합니다. Partner Raid Mode가 설치되어 있으면 레이드 모드에서는 Battle Buddy 설정창을 설정창 키(기본 F6)로만 엽니다. 패드 Back+Y는 Partner Raid Mode의 Y와 겹치지 않도록 레이드 모드에서 꺼집니다.

Partner Raid Mode는 게임 폴더의 `dinput8.dll`로 설치해야 합니다. 이미 다른 모드(예: RE:R Controller Fix)가 `dinput8.dll`을 쓰고 있다면 다음 순서로 둘 다 쓸 수 있습니다.

1. 게임을 종료합니다.
2. 게임 폴더에 있던 Controller Fix의 `dinput8.dll`을 `scripts` 폴더로 옮기고 이름을 `ControllerFix.asi`로 바꿉니다. `ControllerFix.ini`는 게임 폴더에 그대로 둡니다.
3. Partner Raid Mode의 `dinput8.dll`을 게임 폴더에 복사합니다.

이 방법은 ASI Loader(게임 폴더의 `winmm.dll` 등)가 설치되어 있어야 합니다.

## 제거

게임을 종료하고 `scripts`에서 `RERev.BattleBuddy.asi`와 `RERev.BattleBuddy.ini`를 삭제합니다. `scripts`의 `RERev.BattleBuddy.log`도 지워도 됩니다.

## 빌드

Python 3과 MinGW-w64의 `i686-w64-mingw32-gcc`·`i686-w64-mingw32-g++`를 설치한 뒤 `./build.sh /path/to/rerev.exe`를 실행합니다. 빌드 전에 `tools/check_sites.py`가 패치할 위치의 원래 바이트를 확인하고, 결과물은 `build/`에 생성됩니다.
