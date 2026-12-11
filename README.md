# RE Revelations Battle Buddy

Resident Evil Revelations(Steam PC, 빌드 13298487)에서 AI 파트너가 플레이어를 더 가깝게 따라오게 합니다.

- 플레이어가 문을 열 때 파트너가 조금 떨어져 있어도 같이 문을 통과합니다. 원래 게임은 약 1.8m 안에 있을 때만 데려갑니다.
- 파트너가 플레이어와 유지하는 거리를 줄입니다.
- 숙련도를 골라 파트너의 반응, 사격 간격, 연사 길이, 상황 판단 주기와 피해량을 조정합니다.

## 필요한 것

- Resident Evil Revelations Steam PC판
- 게임 폴더의 32비트 ASI Loader(FusionFix를 쓰고 있다면 이미 있습니다)

## 설치

1. 게임을 종료합니다.
2. Steam 라이브러리에서 Resident Evil Revelations를 우클릭하고 **관리 → 로컬 파일 보기**를 선택합니다.
3. `RERev.BattleBuddy.asi`와 `RERev.BattleBuddy.ini`를 게임 폴더의 `scripts`에 복사합니다.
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
| `[Skill] ThinkInterval` | 프리셋 | 시야 확인 등 상황 판단 주기 배율(0.1–2) |
| `[Skill] HeadAim` | `1` | `1`이면 사람형 적의 머리를 조준합니다. 머리를 찾지 못하는 적(동물형 등)은 게임 기본 조준점을 씁니다 |
| `[Skill] Damage` | 프리셋 | 파트너 사격 피해량. 같은 무기로 플레이어가 주는 피해 대비 배율(0–2). `0`은 게임 기본으로, 원래 게임의 파트너 사격은 적을 경직시킬 뿐 거의 피해를 주지 않습니다 |
| `[Follow] DoorRange` | `1000` | 파트너가 문을 함께 통과하는 거리(cm, 0–10000). 게임 기본값은 180 |
| `[Follow] FollowScale` | `0.7` | 파트너 추종 거리 배율(0.2–2). `1`은 원래대로, 작을수록 가까이 붙습니다 |
| `[Panel] Key` | `6` | 설정창 키 F1–F12의 번호 |
| `[Panel] Language` | `en` | 설정창 언어(`en`, `ko`) |
| `[Debug] Log` | `1` | `1`이면 문 판정과 파트너 사격 테이블 값을 `RERev.BattleBuddy.log`에 기록 |

## 레이드 모드와 Partner Raid Mode

Battle Buddy는 캠페인 파트너만 조정합니다. 레이드 모드에 들어가면 Battle Buddy의 숙련도·피해량·머리 조준·문 통과 거리·따라오는 거리는 쉬고 게임 기본값으로 돌아가며, 캠페인으로 돌아오면 다시 적용됩니다.

레이드 모드에 AI 파트너를 데려가려면 Partner Raid Mode(v2.0)를 함께 설치하세요. 레이드 파트너 설정은 Partner Raid Mode 쪽(F8 / 패드 Y, `rev1_raid_bot.ini`)에서 합니다. Partner Raid Mode가 설치되어 있으면 레이드 모드에서는 Battle Buddy 설정창을 설정창 키(기본 F6)로만 엽니다. 패드 Back+Y는 Partner Raid Mode의 Y와 겹치지 않도록 레이드 모드에서 꺼집니다.

Partner Raid Mode는 게임 폴더의 `dinput8.dll`로 설치해야 합니다. 이미 다른 모드(예: RE:R Controller Fix)가 `dinput8.dll`을 쓰고 있다면 다음 순서로 둘 다 쓸 수 있습니다.

1. 게임을 종료합니다.
2. 게임 폴더에 있던 Controller Fix의 `dinput8.dll`을 `scripts` 폴더로 옮기고 이름을 `ControllerFix.asi`로 바꿉니다. `ControllerFix.ini`는 게임 폴더에 그대로 둡니다.
3. Partner Raid Mode의 `dinput8.dll`을 게임 폴더에 복사합니다.

이 방법은 ASI Loader(게임 폴더의 `winmm.dll` 등)가 설치되어 있어야 합니다.

## 제거

게임을 종료하고 `scripts`에서 `RERev.BattleBuddy.asi`와 `RERev.BattleBuddy.ini`를 삭제합니다. 게임 폴더의 `RERev.BattleBuddy.log`도 지워도 됩니다.

## 빌드

Python 3과 MinGW-w64의 `i686-w64-mingw32-gcc`·`i686-w64-mingw32-g++`를 설치한 뒤 `./build.sh /path/to/rerev.exe`를 실행합니다. 결과물은 `build/`에 생성됩니다. 테스트는 `python3 tests/test_raid_settings.py`와 `cc -I src tests/test_raid_pick.c src/raid_pick.c -o /tmp/raid_pick && /tmp/raid_pick`로 실행합니다.
