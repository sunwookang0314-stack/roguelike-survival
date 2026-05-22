# Roguelike Survival

C 프로그래밍 기말 프로젝트. Windows 콘솔 픽셀 액션 서바이벌.

## 파일 구성

- `game.c` — **모든 코드 (단일 파일)**
- `build.bat` — gcc 빌드 스크립트
- `build/game.exe` — 빌드된 실행 파일

## 빌드 & 실행

```bat
build.bat
start build\game.exe
```

또는 직접:

```bat
gcc -std=c99 -O2 game.c -o game.exe -luser32 -lm
game.exe
```

## 조작

| 화면 | 키 |
|---|---|
| 메뉴 / 난이도 | `W` `S` 또는 ↑ ↓, `Enter`, `Esc` |
| 캐릭터 선택 | `A` `D` 또는 ← →, `Enter` |
| 플레이 | `WASD` 8방향 이동, `Esc` 메뉴 |
| 레벨업 | `1` `2` `3` |
| 닉네임 | 영문/숫자, `Backspace`, `Enter`, `Esc` |

## C 수업 학습 내용 사용 위치

코드 안에 `[구조체]`, `[배열]`, `[포인터]`, `[동적메모리]`, `[파일I/O]`, `[함수]`
태그 주석으로 표시.

| 학습 항목 | 위치 |
|---|---|
| **구조체** | `Vec2`, `Player`, `Enemy`, `Bullet`, `RankEntry`, `Game` 정의부 |
| **배열** | `backBuf[]` 화면, `SPR_*` 픽셀 스프라이트, `hasWeapon[3]` 등 |
| **포인터** | 모든 함수의 `Game *`, `Player *`, `qsort` 비교 함수 |
| **동적 메모리** | `game_init` 의 `malloc(MAX_ENEMIES/MAX_BULLETS)`, `rank_load/add` |
| **파일 I/O** | `ranking.c` 의 `fopen/fread/fwrite` (`ranking.dat`) |
| **함수** | 이동·스폰·충돌·발사·렌더·랭킹 전부 함수 단위 분리 |
| **표준 라이브러리** | `qsort`, `rand/srand`, `memcpy`, `sqrtf`, `sprintf` |
