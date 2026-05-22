/* =========================================================================
 *  Roguelike Survival - C 프로그래밍 기말 프로젝트 (단일 파일)
 *  빌드 : gcc game.c -o game.exe -luser32 -lm
 *  실행 : game.exe
 *
 *  [발표 가이드]
 *    이 파일은 14 개 섹션으로 구성되어 있으며, 각 섹션 상단의
 *    "[SECTION N]" 박스에서 발표 포인트와 사용된 학습 개념을 정리한다.
 *
 *  [학습 범위 태그]
 *    [구조체]     SECTION 2  - 모든 게임 객체를 typedef struct 로 모델링
 *    [배열]       SECTION 3  - 화면 백버퍼,  SECTION 4 - 스프라이트
 *                              SECTION 7  - 적/총알 풀 순회
 *    [포인터]     SECTION 6~ - 모든 update/render 가 Game * 를 받음,
 *                              SECTION 12 - qsort 비교 함수
 *    [동적메모리] SECTION 12 - rank_load/add 의 malloc/free,
 *                 SECTION 13 - game_init 의 malloc(MAX_*)
 *    [파일I/O]    SECTION 12 - ranking.dat 의 fopen/fread/fwrite
 *    [함수]       전 영역    - 이동·발사·렌더·충돌을 작은 함수로 분리
 * ========================================================================= */

#include <windows.h>     /* 콘솔 API, GetAsyncKeyState, WriteConsoleOutputA */
#include <stdio.h>       /* sprintf, fopen, fread, fwrite */
#include <stdlib.h>      /* malloc, free, qsort, rand, srand */
#include <string.h>      /* memset, memcpy, strlen, strcpy */
#include <math.h>        /* sqrtf, cosf, sinf */
#include <time.h>        /* time → srand 시드 */
#include <ctype.h>       /* isprint - 이름 입력 필터 */
#include <conio.h>       /* _kbhit, _getch */

/* ============================================================================
 *  [SECTION 1]  화면 / 게임 밸런스 상수 + 식별자(enum) + 색상 매크로
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - "마법의 숫자(magic number)"를 코드에 흩뿌리지 않고 한 곳에 모아
 *      가독성과 유지보수성을 확보 (모든 튜닝값을 여기서만 바꾸면 됨)
 *    - enum 으로 게임 상태/캐릭터/적/무기를 명시적 식별자로 표현
 *      → switch 문에서 컴파일러가 누락 사례를 검출 가능
 * ============================================================================ */

/* ----- 화면 크기 / 풀(Pool) 한계 ----- */
#define SCREEN_W      80                   /* 콘솔 가로 셀 수 */
#define SCREEN_H      30                   /* 콘솔 세로 셀 수 */
#define PLAY_TOP       2                   /* HUD 두 줄 아래가 플레이 영역 시작 */
#define PLAY_BOTTOM   (SCREEN_H - 1)
#define MAX_ENEMIES   200                  /* 동시 존재 가능한 적 최대치 */
#define MAX_BULLETS   200                  /* 동시 존재 가능한 총알 최대치 */
#define MAX_RANK      100                  /* 랭킹 파일에 저장할 최대 항목 */

/* ----- 플레이어 / 무기 밸런스 ----- */
#define HUNTER_HP        100               /* 헌터 시작 HP */
#define MAGE_HP           80               /* 마법사 시작 HP (대신 사거리 강함) */
#define PLAYER_SPEED      14.0f            /* 셀/초 */
#define INVULN_TIME        0.5f            /* 피격 후 무적 시간(초) */
#define FIRE_BOW_CD        0.40f           /* 석궁 발사 간격 */
#define FIRE_WAND_CD       0.55f           /* 마법봉 발사 간격 */
#define FIRE_GRENADE_CD    3.00f           /* 수류탄 발사 간격 */
#define BOW_SPEED         40.0f            /* 석궁 탄속 */
#define WAND_SPEED        30.0f            /* 마법봉 탄속 */
#define BOW_BULLET_LIFE    1.2f            /* 석궁 화살 수명(초) */
#define WAND_BULLET_LIFE   2.0f            /* 마법봉 탄 수명 */
#define BOW_SPREAD         0.6f            /* 다발 발사 시 부채꼴 폭(라디안, ~34도) */
#define GRENADE_RADIUS     6.0f            /* 수류탄 폭발 반경(셀) */
#define GRENADE_LIFE       0.5f            /* 폭발 잔상 표시 시간 */
#define WEAPON_MAX_SHOTS   7               /* 동시 발사 최대 수(만렙 기준) */
#define HP_BAR_LEN        15               /* HP 진행 바 셀 길이 */
#define XP_BAR_LEN        15               /* XP 진행 바 셀 길이 */

/* ----- 식별자(enum) : 의미 있는 이름으로 정수 상수 그룹화 ----- */
enum { CHAR_HUNTER, CHAR_MAGE };
enum { DIFF_EASY,   DIFF_NORMAL, DIFF_HARD };
enum { ENEMY_BAT,   ENEMY_ZOMBIE, ENEMY_SKELETON, ENEMY_BOSS1, ENEMY_BOSS2 };
enum { WEAPON_CROSSBOW, WEAPON_WAND, WEAPON_GRENADE };
enum { STATE_MENU,  STATE_DIFFICULTY, STATE_CHARACTER, STATE_PLAYING,
       STATE_LEVELUP, STATE_GAMEOVER, STATE_VICTORY,   STATE_NAME_INPUT, STATE_QUIT };

/* ----- 콘솔 색상 (Win32 console attribute 비트 마스크) ----- */
#define C_RED     (FOREGROUND_RED|FOREGROUND_INTENSITY)
#define C_YELLOW  (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_INTENSITY)
#define C_GREEN   (FOREGROUND_GREEN|FOREGROUND_INTENSITY)
#define C_BLUE    (FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define C_CYAN    (FOREGROUND_GREEN|FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define C_MAGENTA (FOREGROUND_RED|FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define C_WHITE   (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE|FOREGROUND_INTENSITY)
#define C_GRAY    (FOREGROUND_RED|FOREGROUND_GREEN|FOREGROUND_BLUE)
#define C_DARK    (FOREGROUND_INTENSITY)
#define BG(c)     ((WORD)((c) << 4))       /* 전경색 비트 패턴 → 배경색으로 4비트 시프트 */

/* ============================================================================
 *  [SECTION 2]  핵심 자료형 정의 (struct)  ★ 학습 개념: [구조체]
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 각 게임 객체(플레이어/적/총알/랭킹/전역게임상태)를 typedef struct 로 모델링
 *    - 같은 의미의 데이터끼리 묶어 한 단위로 다룰 수 있고,
 *      배열로 만들면 풀(Pool) 기반 객체 관리가 가능 (enemies[200] 등)
 *    - Game 안에 enemies/bullets 를 포인터로 두어 동적 할당 가능하게 설계
 * ============================================================================ */

/* 2D 좌표/벡터: 위치·속도·방향 등 다용도로 사용 */
typedef struct { float x, y; } Vec2;

/* 플레이어: 캐릭터 1명을 표현하는 모든 상태 */
typedef struct {
    Vec2  pos, lastDir;                    /* 위치, 마지막 이동 방향(석궁 조준에 사용) */
    int   hp, maxHp, alive;                /* 체력 / 최대 체력 / 생존 플래그 */
    int   chartype;                        /* CHAR_HUNTER or CHAR_MAGE */
    int   level, xp;                       /* 현재 레벨 / 누적 경험치 */
    float speed, invulnTimer, dmgMul;      /* 이동속도, 무적 잔여, 데미지 배율 */
    int   hasWeapon[3];                    /* [배열] 보유 무기 플래그 */
    float weaponLevel[3];                  /* [배열] 무기 레벨(0.5 단위 증가) */
    float fireCooldown[3];                 /* [배열] 무기별 다음 발사까지 남은 시간 */
} Player;

/* 적: 한 마리의 몬스터 상태 */
typedef struct {
    Vec2  pos;
    int   hp, maxHp, type, alive;
    int   damage, score, xp;               /* 충돌 데미지 / 처치 점수 / 처치 XP */
    float speed;
} Enemy;

/* 총알/투사체: 무기에서 발사된 발사체 한 발 */
typedef struct {
    Vec2  pos, vel;                        /* 현재 위치, 속도 벡터 */
    int   alive, damage, weaponType;
    int   exploded;                        /* 수류탄: 폭발 1회만 적용하기 위한 플래그 */
    float life, radius;                    /* 남은 수명(초), (수류탄 전용) 폭발 반경 */
} Bullet;

/* 랭킹 항목: 파일에 그대로 직렬화되는 단위 */
typedef struct {
    char name[16];
    int  score, difficulty, character;
} RankEntry;

/* 게임 전역 상태: 모든 모듈이 이 한 구조체의 포인터를 받아 동작 → 결합도↓ */
typedef struct {
    int     state, menuIndex, difficulty, character;
    Player  player;
    Enemy  *enemies;                       /* [동적메모리] - SECTION 13 에서 malloc */
    Bullet *bullets;                       /* [동적메모리] - SECTION 13 에서 malloc */
    int     enemyCount, bulletCount, score;
    float   spawnTimer, gameTime, difficultyMul;
    int     boss1Spawned, boss2Spawned, boss2Killed;
    char    nameInput[16];                 /* 게임 오버/승리 후 이름 입력 버퍼 */
    int     nameLen;
    int     levelupOptions[3], levelupNumOptions;   /* 레벨업 3택 1 선택지 */
} Game;

/* ----- 함수 forward declarations (서로 참조하는 함수들의 시그니처 미리 알리기) ----- */
static int  xp_needed     (int level);
static int  weapon_count  (float lv);
static int  weapon_is_maxed(float lv);
static void start_levelup (Game *g);

/* ============================================================================
 *  [SECTION 3]  콘솔 더블 버퍼 렌더링 시스템   ★ 학습 개념: [배열]
 *  ----------------------------------------------------------------------------
 *  개념 - 더블 버퍼링(Double Buffering)
 *    프레임을 화면이 아닌 메모리 버퍼(backBuf)에 먼저 모두 그린 뒤,
 *    완성된 한 장면을 한 번의 시스템 콜로 화면에 전송하는 기법.
 *    → printf+system("cls") 방식에서 발생하는 깜빡임을 제거한다.
 *
 *  발표 포인트
 *    - CHAR_INFO 배열 하나(80*30=2400칸)에 글자와 색을 함께 저장
 *    - render_putc / render_text / render_text_center / render_bar 의
 *      네 가지 원시 함수만 있으면 모든 UI 를 그릴 수 있다 (단순화)
 * ============================================================================ */

static HANDLE    hConsole;                         /* 활성 화면 버퍼 핸들 */
static CHAR_INFO backBuf[SCREEN_W * SCREEN_H];     /* [배열] 화면 백버퍼 (글자+색) */

/* 콘솔 초기화: 별도 화면 버퍼 생성 + 창 크기 고정 + 커서 숨김 */
static void render_init(void) {
    SMALL_RECT mn = {0, 0, 1, 1};                              /* 임시 축소 윈도우 */
    SMALL_RECT rc = {0, 0, SCREEN_W - 1, SCREEN_H - 1};
    COORD      sz = {SCREEN_W, SCREEN_H};
    CONSOLE_CURSOR_INFO ci = {1, FALSE};                       /* 커서 비표시 */
    hConsole = CreateConsoleScreenBuffer(GENERIC_READ|GENERIC_WRITE, 0, NULL,
                                         CONSOLE_TEXTMODE_BUFFER, NULL);
    SetConsoleActiveScreenBuffer(hConsole);
    SetConsoleWindowInfo(hConsole, TRUE, &mn);                 /* 먼저 축소 후 */
    SetConsoleScreenBufferSize(hConsole, sz);                  /* 버퍼 크기 변경 */
    SetConsoleWindowInfo(hConsole, TRUE, &rc);                 /* 다시 확장 */
    SetConsoleCursorInfo(hConsole, &ci);
}

/* 백버퍼를 공백+회색으로 초기화 (매 프레임 첫 작업) */
static void render_clear(void) {
    int i;
    for (i = 0; i < SCREEN_W * SCREEN_H; i++) {
        backBuf[i].Char.AsciiChar = ' ';
        backBuf[i].Attributes     = C_GRAY;
    }
}

/* 백버퍼 한 장면을 콘솔 화면으로 한 번에 전송 (실제 출력 발생 지점) */
static void render_present(void) {
    COORD      s = {SCREEN_W, SCREEN_H}, o = {0, 0};
    SMALL_RECT r = {0, 0, SCREEN_W - 1, SCREEN_H - 1};
    WriteConsoleOutputA(hConsole, backBuf, s, o, &r);
}

/* (x,y) 좌표에 한 글자 그리기 - 모든 그리기 함수의 최저 단위 */
static void render_putc(int x, int y, char c, WORD col) {
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;  /* 경계 안전 */
    backBuf[y * SCREEN_W + x].Char.AsciiChar = c;
    backBuf[y * SCREEN_W + x].Attributes     = col;
}

/* (x,y) 위치에서 가로 방향으로 문자열 출력 */
static void render_text(int x, int y, const char *s, WORD col) {
    int i;
    for (i = 0; s[i]; i++) render_putc(x + i, y, s[i], col);
}

/* 화면 중앙 정렬로 문자열 출력 (제목/안내문 표시용) */
static void render_text_center(int y, const char *s, WORD col) {
    render_text((SCREEN_W - (int)strlen(s)) / 2, y, s, col);
}

/* HP/XP 공통 진행 바 - filled 칸만 chF/cF, 나머지 chE/cE 로 그림 */
static void render_bar(int x, int y, int len, int filled,
                       char chF, char chE, WORD cF, WORD cE) {
    int i;
    if (filled < 0)   filled = 0;
    if (filled > len) filled = len;
    for (i = 0; i < len; i++)
        render_putc(x + i, y, i < filled ? chF : chE, i < filled ? cF : cE);
}

/* ============================================================================
 *  [SECTION 4]  픽셀 스프라이트 데이터    ★ 학습 개념: [배열]
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 문자열 배열로 "픽셀 아트"를 정의 ( 1 글자 = 1 픽셀 = 콘솔 1 셀 )
 *    - 문자가 색상 코드를 의미 ( 'R' 빨강, 'B' 파랑 … )
 *    - draw_sprite 가 색상 매핑(spr_col) 을 통해 배경색 블록으로 출력
 * ============================================================================ */

static const char *const SPR_HUNTER[] = { "RR", "BB" };       /* 빨간 머리/파란 옷, 2x2 */
static const char *const SPR_MAGE  [] = { "MM", "CC" };       /* 보라 모자/하늘 로브 */
static const char *const SPR_BAT   [] = { "MWM" };            /* 박쥐: 보라 날개 + 흰 몸 */
static const char *const SPR_ZOMBIE[] = { "GR" };             /* 좀비: 초록 몸 + 붉은 입 */
static const char *const SPR_SKEL  [] = { "WD" };             /* 해골: 흰 두개골 + 어두운 몸 */
static const char *const SPR_BOSS1 [] = { "RYR", "RRR" };     /* 중간 보스, 3x2 */
static const char *const SPR_BOSS2 [] = { "YRY", "RRR" };     /* 최종 보스 */

/* 색상 코드 문자 → Win32 컬러 비트 매핑 */
static WORD spr_col(char c) {
    switch (c) {
        case 'R': return C_RED;     case 'Y': return C_YELLOW;
        case 'B': return C_BLUE;    case 'C': return C_CYAN;
        case 'M': return C_MAGENTA; case 'G': return C_GREEN;
        case 'W': return C_WHITE;   case 'D': return C_DARK;
    }
    return C_GRAY;
}

/* 스프라이트 한 장을 (x,y) 좌상단 기준으로 백버퍼에 출력 */
static void draw_sprite(int x, int y, const char *const *d, int pw, int ph) {
    int r, c;
    for (r = 0; r < ph; r++) for (c = 0; c < pw; c++) {
        char ch = d[r][c];
        if (ch == '.' || ch == ' ') continue;                  /* 투명 픽셀 무시 */
        render_putc(x + c, y + r, ' ', BG(spr_col(ch)));       /* 배경색으로 색 블록 */
    }
}

/* ============================================================================
 *  [SECTION 5]  유틸리티 함수 (난수 / 입력 / 게임 공식)
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 작은 역할은 1~3 줄짜리 헬퍼 함수로 분리 → "이름이 곧 문서"
 *    - xp_needed / weapon_count 공식은 HUD 와 게임 로직이 함께 참조하므로
 *      "공식의 단일 출처(Single Source of Truth)" 원칙으로 함수화
 * ============================================================================ */

/* irand(lo,hi): [lo, hi] 폐구간 정수 균등 난수 */
static int irand(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

/* keyheld(vk): 해당 가상키가 "현재" 눌려 있는가? (대각선 이동 등 동시입력 지원) */
static int keyheld(int vk)       { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

/* read_key(): 메뉴 입력용. 화살표 등 확장키는 0x100 + scancode 로 인코딩해 반환 */
static int read_key(void) {
    int c = _getch();
    if (c == 0 || c == 224) return 0x100 + _getch();
    return c;
}

/* 레벨 N → 다음 레벨업까지 필요한 누적 XP (레벨이 오를수록 통이 커짐) */
static int xp_needed(int level)  { return 10 + level * 5; }

/* 무기 레벨 → 동시 발사 개수 (Lv1.0=1, +0.5마다 +1, 최대 WEAPON_MAX_SHOTS) */
static int weapon_count(float lv) {
    int n = (int)(lv * 2.0f - 1.0f);
    if (n < 1) n = 1;
    if (n > WEAPON_MAX_SHOTS) n = WEAPON_MAX_SHOTS;
    return n;
}

/* 만렙 도달 여부: 레벨업 옵션 풀에서 만렙 무기를 제외하기 위한 판정 */
static int weapon_is_maxed(float lv) { return weapon_count(lv) >= WEAPON_MAX_SHOTS; }

/* ============================================================================
 *  [SECTION 6]  플레이어 모듈    ★ 학습 개념: [구조체 + 포인터]
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - player_init: 헌터/마법사에 따라 시작 능력치와 기본 무기를 차별화
 *    - player_update: 키 입력 → 정규화된 방향 벡터 → 위치 갱신
 *      (대각선 이동도 같은 속도로 움직이도록 정규화)
 * ============================================================================ */

/* 캐릭터 종류에 맞춰 모든 능력치를 초기 상태로 리셋 */
static void player_init(Player *p, int chartype) {
    int i;
    p->pos.x = SCREEN_W / 2.0f; p->pos.y = (PLAY_TOP + PLAY_BOTTOM) / 2.0f;
    p->lastDir.x = 1; p->lastDir.y = 0;            /* 시작은 오른쪽을 향함 */
    p->alive = 1; p->invulnTimer = 0; p->chartype = chartype;
    p->level = 1; p->xp = 0; p->dmgMul = 1.0f; p->speed = PLAYER_SPEED;
    for (i = 0; i < 3; i++) {                      /* 무기 배열 초기화 */
        p->hasWeapon[i]    = 0;
        p->weaponLevel[i]  = 1.0f;
        p->fireCooldown[i] = 0;
    }
    if (chartype == CHAR_HUNTER) {                 /* 헌터: 체력 100 + 석궁 */
        p->hp = p->maxHp = HUNTER_HP;
        p->hasWeapon[WEAPON_CROSSBOW] = 1;
    } else {                                       /* 마법사: 체력 80 + 마법봉 */
        p->hp = p->maxHp = MAGE_HP;
        p->hasWeapon[WEAPON_WAND]     = 1;
    }
}

/* 매 프레임 호출: 입력 → 이동 → 경계 클램프 → 무적 시간 감소 */
static void player_update(Game *g, float dt) {
    Player *p = &g->player;
    Vec2  dir = {0, 0};
    float len;
    if (!p->alive) return;
    if (keyheld('W') || keyheld(VK_UP))    dir.y -= 1;
    if (keyheld('S') || keyheld(VK_DOWN))  dir.y += 1;
    if (keyheld('A') || keyheld(VK_LEFT))  dir.x -= 1;
    if (keyheld('D') || keyheld(VK_RIGHT)) dir.x += 1;
    len = sqrtf(dir.x * dir.x + dir.y * dir.y);    /* 입력 벡터 크기 */
    if (len > 0.0001f) {                           /* 0 나누기 방지 */
        dir.x /= len; dir.y /= len;                /* 단위벡터로 정규화 */
        p->lastDir = dir;                          /* 마지막 방향 기억(석궁 조준용) */
    }
    p->pos.x += dir.x * p->speed * dt;
    p->pos.y += dir.y * p->speed * dt * 0.5f;      /* 콘솔 셀 가로:세로 2:1 비율 보정 */
    /* 화면 경계 안에 가두기 (clamp) */
    if (p->pos.x < 1)               p->pos.x = 1;
    if (p->pos.x > SCREEN_W - 2)    p->pos.x = SCREEN_W - 2;
    if (p->pos.y < PLAY_TOP + 1)    p->pos.y = PLAY_TOP + 1;
    if (p->pos.y > PLAY_BOTTOM - 2) p->pos.y = PLAY_BOTTOM - 2;
    if (p->invulnTimer > 0) p->invulnTimer -= dt;
}

/* ============================================================================
 *  [SECTION 7]  적 모듈 (가장자리 스폰 + 플레이어 추적)
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 4 개의 화면 가장자리 중 무작위 한 곳에서 적이 등장
 *    - 모든 적은 매 프레임 플레이어 방향으로 일정 속도 이동 (단순 호밍)
 *    - 죽은 적은 배열 컴팩션(compaction)으로 앞쪽으로 당겨 메모리 절약
 * ============================================================================ */

/* 적 한 마리를 무작위 종류로 스폰. 난이도 배율로 HP/데미지 스케일링 */
static void enemy_spawn(Game *g) {
    Enemy *e; int side, r;
    if (g->enemyCount >= MAX_ENEMIES) return;
    e = &g->enemies[g->enemyCount++];
    side = irand(0, 3);                            /* 0=상 1=하 2=좌 3=우 */
    if      (side == 0) { e->pos.x = (float)irand(0, SCREEN_W - 1); e->pos.y = PLAY_TOP; }
    else if (side == 1) { e->pos.x = (float)irand(0, SCREEN_W - 1); e->pos.y = PLAY_BOTTOM - 1; }
    else if (side == 2) { e->pos.x = 0;            e->pos.y = (float)irand(PLAY_TOP, PLAY_BOTTOM - 1); }
    else                { e->pos.x = SCREEN_W - 1; e->pos.y = (float)irand(PLAY_TOP, PLAY_BOTTOM - 1); }
    r = irand(0, 99);                              /* 출현 확률: 박쥐 60% / 좀비 30% / 해골 10% */
    if      (r < 60) { e->type = ENEMY_BAT;      e->hp = 1; e->speed = 8.0f; e->damage = 5;  e->score = 10;  e->xp = 2;  }
    else if (r < 90) { e->type = ENEMY_ZOMBIE;   e->hp = 4; e->speed = 4.0f; e->damage = 10; e->score = 30;  e->xp = 5;  }
    else             { e->type = ENEMY_SKELETON; e->hp = 8; e->speed = 6.0f; e->damage = 20; e->score = 100; e->xp = 12; }
    /* 난이도 배율 적용 (이지=0.7, 노말=1.0, 하드=1.3) */
    e->hp     = (int)(e->hp     * g->difficultyMul); if (e->hp     < 1) e->hp     = 1;
    e->damage = (int)(e->damage * g->difficultyMul); if (e->damage < 1) e->damage = 1;
    e->maxHp = e->hp; e->alive = 1;
}

/* 모든 적의 위치를 한 프레임 갱신하고, 사망한 적을 배열 앞쪽으로 압축 */
static void enemy_update(Game *g, float dt) {
    Player *p = &g->player;
    int i, j;
    for (i = 0; i < g->enemyCount; i++) {
        Enemy *e = &g->enemies[i];
        Vec2 d; float L;
        if (!e->alive) continue;
        d.x = p->pos.x - e->pos.x; d.y = p->pos.y - e->pos.y;
        L = sqrtf(d.x * d.x + d.y * d.y);
        if (L > 0.001f) { d.x /= L; d.y /= L; }    /* 플레이어 방향 단위벡터 */
        e->pos.x += d.x * e->speed * dt;
        e->pos.y += d.y * e->speed * dt * 0.5f;
    }
    /* 컴팩션: 살아있는 적만 앞으로 모으고 enemyCount 갱신 (메모리 단편화 방지) */
    j = 0;
    for (i = 0; i < g->enemyCount; i++)
        if (g->enemies[i].alive) { if (i != j) g->enemies[j] = g->enemies[i]; j++; }
    g->enemyCount = j;
}

/* ============================================================================
 *  [SECTION 8]  무기 시스템 3 종    ★ 학습 개념: [함수 분리]
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 석궁(헌터)    : 마지막 이동 방향으로 부채꼴 N 발 발사
 *    - 마법봉(마법사) : 가까운 N 마리를 자동 조준해 호밍 발사
 *    - 수류탄(공용)  : 발 밑에 광역 폭발 1 회 ( 반경 데미지 )
 *    - weapon_fire 는 dispatcher 역할: 쿨다운 체크 후 각 fire_* 호출
 *    - N(동시 발사 수) 는 weapon_count(weaponLevel) 공식으로 자동 산출
 * ============================================================================ */

/* 총알 풀에 한 개를 등록 (모든 fire_* 의 공통 백엔드) */
static void spawn_bullet(Game *g, Vec2 pos, Vec2 vel, int dmg, int type,
                         float life, float radius) {
    Bullet *b;
    if (g->bulletCount >= MAX_BULLETS) return;
    b = &g->bullets[g->bulletCount++];
    b->pos = pos; b->vel = vel;
    b->damage = dmg; b->weaponType = type;
    b->life = life; b->radius = radius;
    b->alive = 1; b->exploded = 0;
}

/* 석궁 발사: lastDir 을 기준으로 회전행렬을 써서 부채꼴 N 발 */
static void fire_crossbow(Game *g) {
    Player *p   = &g->player;
    Vec2    d   = p->lastDir;
    int     n   = weapon_count(p->weaponLevel[WEAPON_CROSSBOW]);
    int     dmg = (int)(3 * p->dmgMul * p->weaponLevel[WEAPON_CROSSBOW]);
    float   spread = (n == 1) ? 0.0f : BOW_SPREAD;
    int     i;
    if (d.x == 0 && d.y == 0) d.x = 1;             /* 정지 상태면 오른쪽 기본 */
    for (i = 0; i < n; i++) {
        /* off : -spread/2 ~ +spread/2 사이 균등 분포 각도 */
        float off = (n == 1) ? 0.0f : (-spread * 0.5f + spread * i / (n - 1));
        float cs = cosf(off), sn = sinf(off);
        float rdx = d.x * cs - d.y * sn;           /* 2D 회전행렬 적용 */
        float rdy = d.x * sn + d.y * cs;
        Vec2  v = { rdx * BOW_SPEED, rdy * BOW_SPEED * 0.5f };
        spawn_bullet(g, p->pos, v, dmg, WEAPON_CROSSBOW, BOW_BULLET_LIFE, 0);
    }
}

/* 마법봉 발사: 가까운 적부터 N 마리를 골라 자동 조준 (한 적에게 중복 X) */
static void fire_wand(Game *g) {
    Player *p   = &g->player;
    int     n   = weapon_count(p->weaponLevel[WEAPON_WAND]);
    int     dmg = (int)(4 * p->dmgMul * p->weaponLevel[WEAPON_WAND]);
    int     fired[MAX_ENEMIES];                    /* 이미 조준한 적 표시 */
    int     i, k;
    for (i = 0; i < g->enemyCount; i++) fired[i] = 0;
    for (k = 0; k < n; k++) {                      /* k 번째 발사할 탄 */
        int   nearest = -1;
        float nd2     = 1e9f;
        for (i = 0; i < g->enemyCount; i++) {      /* 가장 가까운 미조준 적 찾기 */
            float dx, dy, d2;
            if (!g->enemies[i].alive || fired[i]) continue;
            dx = g->enemies[i].pos.x - p->pos.x;
            dy = (g->enemies[i].pos.y - p->pos.y) * 2.0f;   /* 2:1 비율 보정 */
            d2 = dx * dx + dy * dy;
            if (d2 < nd2) { nd2 = d2; nearest = i; }
        }
        if (nearest < 0) break;                    /* 대상 부족하면 중단 */
        fired[nearest] = 1;
        {
            float dx = g->enemies[nearest].pos.x - p->pos.x;
            float dy = g->enemies[nearest].pos.y - p->pos.y;
            float L  = sqrtf(dx * dx + dy * dy);
            Vec2  v;
            if (L < 0.001f) L = 1;
            v.x = dx / L * WAND_SPEED;
            v.y = dy / L * WAND_SPEED * 0.5f;
            spawn_bullet(g, p->pos, v, dmg, WEAPON_WAND, WAND_BULLET_LIFE, 0);
        }
    }
}

/* 수류탄 발사: 플레이어 위치에 폭발 1 회 (충돌 단계에서 광역 데미지 적용) */
static void fire_grenade(Game *g) {
    Player *p = &g->player;
    Vec2    z = {0, 0};                            /* 속도 0 - 폭발은 제자리 */
    int     dmg = (int)(8 * p->dmgMul * p->weaponLevel[WEAPON_GRENADE]);
    spawn_bullet(g, p->pos, z, dmg, WEAPON_GRENADE, GRENADE_LIFE, GRENADE_RADIUS);
}

/* dispatcher: 각 무기의 쿨다운을 dt 만큼 감소시키고 0 이하면 발사 + 쿨다운 리셋 */
static void weapon_fire(Game *g, float dt) {
    Player *p = &g->player;
    if (p->hasWeapon[WEAPON_CROSSBOW]) {
        p->fireCooldown[WEAPON_CROSSBOW] -= dt;
        if (p->fireCooldown[WEAPON_CROSSBOW] <= 0) {
            p->fireCooldown[WEAPON_CROSSBOW] = FIRE_BOW_CD;
            fire_crossbow(g);
        }
    }
    if (p->hasWeapon[WEAPON_WAND]) {
        p->fireCooldown[WEAPON_WAND] -= dt;
        if (p->fireCooldown[WEAPON_WAND] <= 0) {
            p->fireCooldown[WEAPON_WAND] = FIRE_WAND_CD;
            fire_wand(g);
        }
    }
    if (p->hasWeapon[WEAPON_GRENADE]) {
        p->fireCooldown[WEAPON_GRENADE] -= dt;
        if (p->fireCooldown[WEAPON_GRENADE] <= 0) {
            p->fireCooldown[WEAPON_GRENADE] = FIRE_GRENADE_CD;
            fire_grenade(g);
        }
    }
}

/* 모든 총알을 한 프레임 진행 + 수명/화면 벗어남 정리 */
static void bullet_update(Game *g, float dt) {
    int i, j;
    for (i = 0; i < g->bulletCount; i++) {
        Bullet *b = &g->bullets[i];
        if (!b->alive) continue;
        b->pos.x += b->vel.x * dt; b->pos.y += b->vel.y * dt;
        b->life  -= dt;
        if (b->life <= 0) b->alive = 0;
        if (b->weaponType != WEAPON_GRENADE) {      /* 수류탄은 제자리 폭발이라 경계 검사 X */
            if (b->pos.x < 0 || b->pos.x >= SCREEN_W ||
                b->pos.y < PLAY_TOP || b->pos.y > PLAY_BOTTOM) b->alive = 0;
        }
    }
    /* 죽은 총알 컴팩션 */
    j = 0;
    for (i = 0; i < g->bulletCount; i++)
        if (g->bullets[i].alive) { if (i != j) g->bullets[j] = g->bullets[i]; j++; }
    g->bulletCount = j;
}

/* ============================================================================
 *  [SECTION 9]  충돌 판정 + 보스 트리거 + 레벨업 카드
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 충돌: 원-원(반경 비교) 방식. y 축에 *2 보정으로 콘솔 비율 처리
 *    - 보스: 누적 점수가 임계값을 넘으면 자동 등장 (난이도별 임계 다름)
 *    - 레벨업: 캐릭터 전용 무기 + 만렙 무기는 풀에서 자동 제외해
 *              "이미 만렙인데 또 같은 옵션이 뜨는" 문제를 차단
 * ============================================================================ */

/* 적 처치 시 점수/XP 가산 + 보스 사망 플래그 처리 */
static void award_kill(Game *g, Enemy *e) {
    g->score     += e->score;
    g->player.xp += e->xp;
    e->alive      = 0;
    if (e->type == ENEMY_BOSS1) g->score += 1000;                  /* 보너스 */
    if (e->type == ENEMY_BOSS2) { g->score += 5000; g->boss2Killed = 1; }  /* 게임 클리어 */
}

/* 매 프레임 호출: 총알-적 충돌 → 적-플레이어 충돌 → 레벨업 체크 순서 */
static void check_collisions(Game *g) {
    Player *p = &g->player;
    int bi, ei, need;

    /* (1) 총알 vs 적 */
    for (bi = 0; bi < g->bulletCount; bi++) {
        Bullet *b = &g->bullets[bi];
        if (!b->alive) continue;
        if (b->weaponType == WEAPON_GRENADE) {
            /* 수류탄: 한 번 폭발 시 반경 내 모든 적에게 광역 데미지 */
            if (b->exploded) continue;
            for (ei = 0; ei < g->enemyCount; ei++) {
                Enemy *e = &g->enemies[ei];
                float dx, dy;
                if (!e->alive) continue;
                dx = e->pos.x - b->pos.x; dy = (e->pos.y - b->pos.y) * 2.0f;
                if (dx * dx + dy * dy <= b->radius * b->radius) {
                    e->hp -= b->damage;
                    if (e->hp <= 0) award_kill(g, e);
                }
            }
            b->exploded = 1;
        } else {
            /* 일반 총알: 가장 먼저 충돌한 적에게만 데미지 + 총알 제거 */
            for (ei = 0; ei < g->enemyCount; ei++) {
                Enemy *e = &g->enemies[ei];
                float dx, dy;
                if (!e->alive) continue;
                dx = e->pos.x - b->pos.x; dy = (e->pos.y - b->pos.y) * 2.0f;
                if (dx * dx + dy * dy <= 4.0f) {                    /* 반경 2셀 */
                    e->hp -= b->damage; b->alive = 0;
                    if (e->hp <= 0) award_kill(g, e);
                    break;
                }
            }
        }
    }

    /* (2) 적 vs 플레이어 - 무적 시간 동안은 무시 */
    if (p->invulnTimer <= 0 && p->alive) {
        for (ei = 0; ei < g->enemyCount; ei++) {
            Enemy *e = &g->enemies[ei];
            float dx, dy;
            if (!e->alive) continue;
            dx = e->pos.x - p->pos.x; dy = (e->pos.y - p->pos.y) * 2.0f;
            if (dx * dx + dy * dy <= 9.0f) {                        /* 반경 3셀 */
                p->hp -= e->damage; p->invulnTimer = INVULN_TIME;
                if (p->hp <= 0) { p->hp = 0; p->alive = 0; }
                break;
            }
        }
    }

    /* (3) 레벨업 트리거 - 필요 XP 도달 시 상태 전이 */
    need = xp_needed(p->level);
    if (p->xp >= need) {
        p->xp -= need; p->level++;
        g->state = STATE_LEVELUP;
        start_levelup(g);
    }
}

/* 누적 점수가 임계값을 넘으면 중간 보스 / 최종 보스를 등장시킴 */
static void check_boss_trigger(Game *g) {
    int t1, t2; Enemy *e;
    if      (g->difficulty == DIFF_EASY)   { t1 = 800;  t2 = 3000; }
    else if (g->difficulty == DIFF_NORMAL) { t1 = 1500; t2 = 5000; }
    else                                   { t1 = 2500; t2 = 7000; }

    if (!g->boss1Spawned && g->score >= t1 && g->enemyCount < MAX_ENEMIES) {
        e = &g->enemies[g->enemyCount++];
        e->pos.x = SCREEN_W / 2.0f; e->pos.y = PLAY_TOP + 1;
        e->type  = ENEMY_BOSS1;
        e->hp    = e->maxHp = (int)(90 * g->difficultyMul);
        e->speed = 2.5f; e->damage = (int)(30 * g->difficultyMul);
        e->score = 0;    e->xp = 50; e->alive = 1;
        g->boss1Spawned = 1;
    }
    if (!g->boss2Spawned && g->score >= t2 && g->enemyCount < MAX_ENEMIES) {
        e = &g->enemies[g->enemyCount++];
        e->pos.x = SCREEN_W / 2.0f; e->pos.y = PLAY_TOP + 1;
        e->type  = ENEMY_BOSS2;
        e->hp    = e->maxHp = (int)(240 * g->difficultyMul);
        e->speed = 3.0f; e->damage = (int)(50 * g->difficultyMul);
        e->score = 0;    e->xp = 200; e->alive = 1;
        g->boss2Spawned = 1;
    }
}

/*
 * 레벨업 3 택 1 후보 풀을 만들고 셔플해서 3 개를 노출
 *   옵션 코드: 0=HP+ 1=Speed+ 2=DMG+ 3=Crossbow 4=Wand 5=Grenade
 *   - 상대 캐릭터 전용 무기는 풀에서 제외 (헌터에게 마법봉이 안 뜸)
 *   - 만렙 도달 무기도 풀에서 제외 (무의미한 카드 방지)
 */
static void start_levelup(Game *g) {
    Player *p = &g->player;
    int pool[5], n = 0, i, j, t;
    pool[n++] = 0; pool[n++] = 1; pool[n++] = 2;            /* 능력치 3종은 항상 후보 */
    if (g->character == CHAR_HUNTER) {
        if (!weapon_is_maxed(p->weaponLevel[WEAPON_CROSSBOW])) pool[n++] = 3;
    } else {
        if (!weapon_is_maxed(p->weaponLevel[WEAPON_WAND]))     pool[n++] = 4;
    }
    if (!weapon_is_maxed(p->weaponLevel[WEAPON_GRENADE])) pool[n++] = 5;

    /* Fisher-Yates 셔플: O(n) 시간에 균등 무작위 순열 생성 */
    for (i = n - 1; i > 0; i--) {
        j = irand(0, i);
        t = pool[i]; pool[i] = pool[j]; pool[j] = t;
    }
    g->levelupNumOptions = (n < 3) ? n : 3;
    for (i = 0; i < g->levelupNumOptions; i++) g->levelupOptions[i] = pool[i];
}

/* 사용자가 1/2/3 으로 선택한 옵션을 실제 능력치에 반영 */
static void apply_levelup(Game *g, int idx) {
    Player *p = &g->player;
    int opt;
    if (idx < 0 || idx >= g->levelupNumOptions) return;
    opt = g->levelupOptions[idx];
    if      (opt == 0) { p->maxHp = (int)(p->maxHp * 1.2f); p->hp = p->maxHp; }  /* HP +20% + 풀회복 */
    else if (opt == 1)   p->speed  *= 1.15f;                                     /* 이동속도 +15% */
    else if (opt == 2)   p->dmgMul *= 1.2f;                                      /* 데미지 +20% */
    else {                                                                       /* 무기 획득/강화 */
        int w = opt - 3;                       /* 3→0=석궁 4→1=마법봉 5→2=수류탄 */
        p->hasWeapon[w]    = 1;
        p->weaponLevel[w] += 0.5f;             /* 0.5 마다 +1 발 */
    }
    g->state = STATE_PLAYING;
}

/* 한 프레임 게임 업데이트 - 모든 시스템을 정해진 순서로 호출하는 "지휘자" */
static void game_update(Game *g, float dt) {
    float sr;
    g->gameTime   += dt;
    g->spawnTimer -= dt;
    sr = 0.8f / g->difficultyMul - g->gameTime * 0.005f;       /* 시간이 지날수록 빠르게 스폰 */
    if (sr < 0.15f) sr = 0.15f;
    if (g->spawnTimer <= 0) { g->spawnTimer = sr; enemy_spawn(g); }
    player_update(g, dt); enemy_update(g, dt);
    weapon_fire (g, dt);  bullet_update(g, dt);
    check_collisions(g);  check_boss_trigger(g);
}

/* ============================================================================
 *  [SECTION 10]  HUD : 화면 상단 정보 표시
 *  ----------------------------------------------------------------------------
 *  표시 항목 (1줄):  HP 바 | XP 바 | LV | SCORE | TIME
 *  표시 항목 (2줄):  보유 무기 + 동시 발사 수 (만렙 시 MAX 표기)
 * ============================================================================ */

static void render_hud(Game *g) {
    char buf[128];
    Player *p = &g->player;
    int hpBars, xpBars, need, x, i;

    /* HP 바 (숫자 없이 바 하나로 통일 - 두 개 표시했을 때의 과잉 정보 제거) */
    render_text(0, 0, "HP[", C_WHITE);
    hpBars = (p->hp * HP_BAR_LEN) / (p->maxHp > 0 ? p->maxHp : 1);
    render_bar(3, 0, HP_BAR_LEN, hpBars, '#', '.', C_RED, C_DARK);
    render_putc(3 + HP_BAR_LEN, 0, ']', C_WHITE);

    /* XP 바 - 필요 XP 가 가득 차면 레벨업. 레벨이 오를수록 통이 커진다 */
    render_text(22, 0, "XP[", C_WHITE);
    need   = xp_needed(p->level);
    xpBars = (p->xp * XP_BAR_LEN) / (need > 0 ? need : 1);
    render_bar(25, 0, XP_BAR_LEN, xpBars, '=', '.', C_GREEN, C_DARK);
    render_putc(25 + XP_BAR_LEN, 0, ']', C_WHITE);

    sprintf(buf, "LV.%d", p->level);
    render_text(43, 0, buf, C_YELLOW);

    sprintf(buf, "SCORE:%-6d TIME:%5.1f", g->score, g->gameTime);
    render_text(SCREEN_W - 28, 0, buf, C_CYAN);

    /* 무기 라인 - 만렙 도달 시 "MAX" 표기로 추가 강화 불가임을 명시 */
    render_text(0, 1, "WPN:", C_GRAY);
    x = 5;
    for (i = 0; i < 3; i++) {
        const char *nm; WORD col; int cnt, maxed;
        if (!p->hasWeapon[i]) continue;
        nm    = (i == 0) ? "Bow" : (i == 1) ? "Wand" : "Bomb";
        col   = (i == 0) ? C_YELLOW : (i == 1) ? C_CYAN : C_RED;
        cnt   = (i == WEAPON_GRENADE) ? 1 : weapon_count(p->weaponLevel[i]);
        maxed = (i != WEAPON_GRENADE) && weapon_is_maxed(p->weaponLevel[i]);
        if (maxed) sprintf(buf, "[%s x%d MAX] ", nm, cnt);
        else       sprintf(buf, "[%s x%d] ",     nm, cnt);
        render_text(x, 1, buf, col);
        x += (int)strlen(buf);
    }
}

/* ============================================================================
 *  [SECTION 11]  화면별 렌더링 함수 (플레이/레벨업/엔딩/이름입력)
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - render_play : 적/총알/플레이어를 한 프레임에 모두 그리고 HUD 호출
 *    - render_levelup : 플레이 화면 위에 푸른 카드창 오버레이
 *    - render_end_screen : 게임 오버와 승리 화면이 같은 레이아웃이라 공통화
 * ============================================================================ */

/* 게임 플레이 화면: 배경선 + 모든 적 + 모든 총알 + 플레이어 + HUD */
static void render_play(Game *g) {
    Player *p = &g->player;
    int i, x;
    render_clear();
    /* HUD 와 플레이 영역을 시각적으로 구분하는 가로 구분선 */
    for (x = 0; x < SCREEN_W; x++) render_putc(x, PLAY_TOP - 1, '-', C_DARK);

    /* 적 스프라이트 출력 */
    for (i = 0; i < g->enemyCount; i++) {
        Enemy *e = &g->enemies[i];
        int ex, ey;
        if (!e->alive) continue;
        ex = (int)e->pos.x; ey = (int)e->pos.y;
        switch (e->type) {
            case ENEMY_BAT:      draw_sprite(ex - 1, ey,     SPR_BAT,    3, 1); break;
            case ENEMY_ZOMBIE:   draw_sprite(ex - 1, ey,     SPR_ZOMBIE, 2, 1); break;
            case ENEMY_SKELETON: draw_sprite(ex - 1, ey,     SPR_SKEL,   2, 1); break;
            case ENEMY_BOSS1:    draw_sprite(ex - 1, ey - 1, SPR_BOSS1,  3, 2); break;
            case ENEMY_BOSS2:    draw_sprite(ex - 1, ey - 1, SPR_BOSS2,  3, 2); break;
        }
    }

    /* 총알 / 폭발 효과 */
    for (i = 0; i < g->bulletCount; i++) {
        Bullet *b = &g->bullets[i];
        if (!b->alive) continue;
        if (b->weaponType == WEAPON_GRENADE) {
            /* 수류탄: 타원형 폭발 잔상을 '*' 로 시각화 */
            int cx = (int)b->pos.x, cy = (int)b->pos.y, r = (int)b->radius, dx, dy;
            for (dy = -r / 2; dy <= r / 2; dy++)
                for (dx = -r; dx <= r; dx++)
                    if (dx * dx + dy * dy * 4 <= r * r)
                        render_putc(cx + dx, cy + dy, '*', C_YELLOW);
        } else {
            /* 화살 '-' 노란색,  마법탄 '*' 청록색 */
            char ch  = (b->weaponType == WEAPON_CROSSBOW) ? '-' : '*';
            WORD col = (b->weaponType == WEAPON_CROSSBOW) ? C_YELLOW : C_CYAN;
            render_putc((int)b->pos.x, (int)b->pos.y, ch, col);
        }
    }

    /* 플레이어 (무적 시간 동안은 깜빡임으로 피격 표현) */
    if (!(p->invulnTimer > 0 && (int)(p->invulnTimer * 20) % 2 == 0)) {
        const char *const *spr = (p->chartype == CHAR_HUNTER) ? SPR_HUNTER : SPR_MAGE;
        draw_sprite((int)p->pos.x - 1, (int)p->pos.y, spr, 2, 2);
    }

    render_hud(g);
}

/* 레벨업 카드창 (플레이 화면 위에 푸른 패널 오버레이) */
static void render_levelup(Game *g) {
    static const char *LABELS[6] = {
        "Max HP   +20%",     "Speed    +15%",       "Damage   +20%",
        "Crossbow (direct)", "Magic Wand (homing)", "Grenade  (AOE)"
    };
    int px = (SCREEN_W - 42) / 2, py = (SCREEN_H - 12) / 2, x, y, i;
    /* 패널 배경: 파란색으로 42x12 사각형 채움 */
    for (y = 0; y < 12; y++) for (x = 0; x < 42; x++)
        render_putc(px + x, py + y, ' ', BG(C_BLUE) | C_WHITE);
    render_text_center(py + 1, "*** LEVEL UP ***",   BG(C_BLUE) | C_YELLOW);
    render_text_center(py + 3, "Choose an upgrade:", BG(C_BLUE) | C_WHITE);
    for (i = 0; i < g->levelupNumOptions; i++) {
        char buf[80];
        sprintf(buf, "[%d]  %s", i + 1, LABELS[g->levelupOptions[i]]);
        render_text(px + 4, py + 5 + i * 2, buf, BG(C_BLUE) | C_WHITE);
    }
    render_text_center(py + 10, "Press 1 / 2 / 3", BG(C_BLUE) | C_GRAY);
}

/* 게임 오버 / 승리 공통 레이아웃 (제목, 부제, 점수, 시간만 다름) */
static void render_end_screen(Game *g, const char *title, WORD titleCol, const char *sub) {
    char buf[64];
    render_clear();
    render_text_center(8, title, titleCol);
    if (sub) render_text_center(9, sub, C_CYAN);
    sprintf(buf, "Final Score : %d", g->score);   render_text_center(11, buf, C_YELLOW);
    sprintf(buf, "Time : %.1f sec", g->gameTime); render_text_center(12, buf, C_GRAY);
    render_text_center(SCREEN_H - 3, "[ENTER] Save name    [ESC] Menu", C_DARK);
}
static void render_gameover(Game *g) {
    render_end_screen(g, "G A M E   O V E R", C_RED, NULL);
}
static void render_victory(Game *g) {
    render_end_screen(g, "*  V  I  C  T  O  R  Y  *", C_YELLOW,
                      "You defeated the final boss!");
}

/* 이름 입력 화면 - 영문/숫자 8 자까지 입력받아 랭킹에 저장할 이름 결정 */
static void render_name_input(Game *g) {
    char buf[64];
    int  bx = (SCREEN_W - 12) / 2, i;
    render_clear();
    render_text_center(8, "ENTER YOUR NAME (max 8 chars)", C_YELLOW);
    sprintf(buf, "Score: %d", g->score); render_text_center(10, buf, C_GRAY);
    /* 밑줄 형태의 빈칸과 입력된 문자 표시 */
    for (i = 0; i < 12; i++)         render_putc(bx + i, 13, '_', C_WHITE);
    for (i = 0; i < g->nameLen; i++) render_putc(bx + 2 + i, 13, g->nameInput[i], C_CYAN);
    render_text_center(SCREEN_H - 3,
        "[A-Z/0-9] Type   [BACK] Erase   [ENTER] Save   [ESC] Skip", C_DARK);
}

/* ============================================================================
 *  [SECTION 12]  메뉴 화면 (시작/난이도/캐릭터 선택)
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 세 메뉴 모두 리스트 형태라 render_menu_list 한 함수로 추상화
 *    - 캐릭터 선택만 좌우 배치 스프라이트 미리보기가 있어 별도 함수
 * ============================================================================ */

/* 공통 리스트 메뉴 그리기 (선택 항목은 '> ... <' 강조) */
static void render_menu_list(const char *title, const char **items, int n, int sel, const char *hint) {
    int i;
    render_clear();
    render_text_center(5, title, C_RED);
    for (i = 0; i < n; i++) {
        char buf[80];
        sprintf(buf, sel == i ? "> %s <" : "  %s  ", items[i]);
        render_text_center(11 + i * 2, buf, sel == i ? C_YELLOW : C_GRAY);
    }
    render_text_center(SCREEN_H - 3, hint, C_DARK);
}
static void render_menu(Game *g) {
    static const char *it[3] = {"START GAME", "RANKING", "QUIT"};
    render_menu_list("====  ROGUELIKE  SURVIVAL  ====", it, 3, g->menuIndex,
                     "[W/S or Up/Down] Move   [ENTER] Select   [ESC] Quit");
}
static void render_difficulty(Game *g) {
    static const char *it[3] = {
        "EASY    (weaker, x0.7)", "NORMAL  (balanced)", "HARD    (tougher, x1.3)"
    };
    render_menu_list("SELECT DIFFICULTY", it, 3, g->menuIndex,
                     "[W/S] Move   [ENTER] OK   [ESC] Back");
}
/* 캐릭터 선택: 두 스프라이트를 좌우로 보여주고 선택 항목을 노란색 강조 */
static void render_character(Game *g) {
    int  sel = g->menuIndex;
    WORD c1  = (sel == 0) ? C_YELLOW : C_GRAY;
    WORD c2  = (sel == 1) ? C_YELLOW : C_GRAY;
    render_clear();
    render_text_center(3, "SELECT CHARACTER", C_RED);
    draw_sprite(27, 10, SPR_HUNTER, 2, 2);
    render_text(22, 13, (sel == 0) ? "> HUNTER <" : "  HUNTER  ", c1);
    render_text(22, 14, "HP100 / Bow", c1);
    draw_sprite(53, 10, SPR_MAGE, 2, 2);
    render_text(48, 13, (sel == 1) ? "> MAGE   <" : "  MAGE    ", c2);
    render_text(48, 14, "HP80  / Wand", c2);
    render_text_center(SCREEN_H - 3, "[A/D or Left/Right] Move   [ENTER] Start   [ESC] Back", C_DARK);
}

/* ============================================================================
 *  [SECTION 13]  랭킹 시스템   ★ 학습 개념: [파일I/O] + [동적메모리] + [포인터]
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - 점수를 ranking.dat 에 RankEntry 구조체 그대로 바이너리로 저장
 *      → 텍스트 파싱 불필요, 빠르고 단순 (단, 구조체 변경 시 호환성 주의)
 *    - 로드 시 파일 크기로 항목 수를 계산하고 그만큼 malloc
 *    - qsort 로 점수 내림차순 정렬 (비교 함수는 const void* 두 개)
 *    - 마지막에 반드시 free → 메모리 누수 방지
 * ============================================================================ */

#define RANK_FILE "ranking.dat"

/* qsort 비교 함수: 점수 내림차순 (b - a) */
static int rank_cmp_desc(const void *a, const void *b) {
    return ((const RankEntry *)b)->score - ((const RankEntry *)a)->score;
}

/* 랭킹 파일을 읽어 새 배열을 동적 할당하고 호출자에게 소유권을 넘김 */
static int rank_load(RankEntry **out, int *count) {
    FILE *fp; long sz; int n; RankEntry *arr;
    *out = NULL; *count = 0;
    fp = fopen(RANK_FILE, "rb");                                  /* [파일I/O] 읽기 */
    if (!fp) return 0;                                            /* 첫 실행 시 파일 없음 */
    fseek(fp, 0, SEEK_END); sz = ftell(fp); fseek(fp, 0, SEEK_SET);
    n = (int)(sz / (long)sizeof(RankEntry));
    if (n <= 0)       { fclose(fp); return 0; }
    if (n > MAX_RANK) n = MAX_RANK;
    arr = (RankEntry *)malloc(sizeof(RankEntry) * (size_t)n);    /* [동적메모리] */
    if (!arr) { fclose(fp); return 0; }
    if ((int)fread(arr, sizeof(RankEntry), (size_t)n, fp) != n) {
        free(arr); fclose(fp); return 0;
    }
    fclose(fp);
    qsort(arr, (size_t)n, sizeof(RankEntry), rank_cmp_desc);     /* 내림차순 정렬 */
    *out = arr; *count = n;
    return 1;
}

/* 새 점수를 추가하고 정렬한 뒤 상위 MAX_RANK 만 파일에 다시 저장 */
static int rank_add(RankEntry e) {
    RankEntry *old = NULL, *na;
    int oldN = 0, newN; FILE *fp;
    rank_load(&old, &oldN);                                       /* 기존 항목 로드 */
    newN = oldN + 1;
    na = (RankEntry *)malloc(sizeof(RankEntry) * (size_t)newN);  /* [동적메모리] */
    if (!na) { if (old) free(old); return 0; }
    if (oldN > 0 && old) memcpy(na, old, sizeof(RankEntry) * (size_t)oldN);
    na[oldN] = e;                                                 /* 새 항목 추가 */
    qsort(na, (size_t)newN, sizeof(RankEntry), rank_cmp_desc);
    if (newN > MAX_RANK) newN = MAX_RANK;                         /* 상위만 보존 */
    fp = fopen(RANK_FILE, "wb");                                  /* [파일I/O] 쓰기 */
    if (fp) { fwrite(na, sizeof(RankEntry), (size_t)newN, fp); fclose(fp); }
    free(na); if (old) free(old);                                 /* 누수 방지 */
    return 1;
}

/* 랭킹 화면: TOP10 표시 후 아무 키 입력 시 메뉴로 복귀 */
static void render_ranking_screen(void) {
    static const char *DN[3] = {"Easy", "Normal", "Hard"};
    static const char *CN[2] = {"Hunter", "Mage"};
    RankEntry *arr = NULL;
    int n = 0, i, waiting = 1;
    rank_load(&arr, &n);
    if (n > 10) n = 10;
    while (waiting) {
        render_clear();
        render_text_center(2, "=====  TOP 10 RANKING  =====", C_RED);
        render_text(7, 4, "Rank  Name        Score   Diff       Char", C_YELLOW);
        render_text(7, 5, "--------------------------------------------", C_DARK);
        if (n == 0) render_text_center(10, "No data yet. Play a game!", C_GRAY);
        for (i = 0; i < n; i++) {
            char buf[128];
            int  d = arr[i].difficulty, c = arr[i].character;
            WORD col;
            if (d < 0 || d > 2) d = 1;                /* 깨진 파일 방어 */
            if (c < 0 || c > 1) c = 0;
            sprintf(buf, "%2d   %-10s %6d   %-9s  %-8s",
                    i + 1, arr[i].name, arr[i].score, DN[d], CN[c]);
            col = (i == 0) ? C_YELLOW : (i < 3) ? C_CYAN : C_WHITE;
            render_text(7, 6 + i, buf, col);
        }
        render_text_center(SCREEN_H - 3, "Press any key to return", C_DARK);
        render_present();
        if (_kbhit()) { _getch(); waiting = 0; }
        Sleep(33);
    }
    if (arr) free(arr);                               /* 누수 방지 */
}

/* ============================================================================
 *  [SECTION 14]  게임 인스턴스 라이프사이클 + main 상태 머신
 *  ----------------------------------------------------------------------------
 *  발표 포인트
 *    - game_init/free 가 동적 할당 자원의 수명을 책임짐 (RAII 비슷한 패턴)
 *    - main 은 enum STATE_* 를 키로 한 switch 분기로 매 프레임 한 화면만 처리
 *    - QueryPerformanceCounter 로 정확한 dt 를 측정해 프레임 독립 이동 보장
 * ============================================================================ */

/* 프로세스 시작 시 1회: 전역 풀 메모리를 미리 확보해 게임 중 할당 비용 0 */
static void game_init(Game *g) {
    g->state = STATE_MENU; g->menuIndex = 0;
    g->difficulty = DIFF_NORMAL; g->character = CHAR_HUNTER;
    g->enemyCount = 0; g->bulletCount = 0;
    g->enemies = (Enemy  *)malloc(sizeof(Enemy)  * MAX_ENEMIES); /* [동적메모리] */
    g->bullets = (Bullet *)malloc(sizeof(Bullet) * MAX_BULLETS); /* [동적메모리] */
}
/* 프로세스 종료 직전 1회: 동적 할당 자원 정리 */
static void game_free(Game *g) { free(g->enemies); free(g->bullets); }

/* 새 게임 시작: 통계/플래그/플레이어 상태를 모두 초기화 */
static void game_start(Game *g) {
    g->enemyCount = 0; g->bulletCount = 0;
    g->spawnTimer = 0; g->gameTime = 0; g->score = 0;
    g->boss1Spawned = 0; g->boss2Spawned = 0; g->boss2Killed = 0;
    g->nameLen = 0; memset(g->nameInput, 0, sizeof(g->nameInput));
    g->difficultyMul = (g->difficulty == DIFF_EASY)   ? 0.7f
                     : (g->difficulty == DIFF_NORMAL) ? 1.0f : 1.3f;
    player_init(&g->player, g->character);
}

/* ----- 메뉴 입력에서 자주 쓰는 키 매핑 ----- */
#define K_UP    (0x100 + 72)
#define K_DOWN  (0x100 + 80)
#define K_LEFT  (0x100 + 75)
#define K_RIGHT (0x100 + 77)
#define K_ESC   27
#define K_ENTER 13
#define K_BACK  8

/* 위/아래 메뉴 항목 이동을 공통화 (start 메뉴와 난이도 메뉴가 같은 패턴) */
static int menu_nav_key(int k, int *idx, int max) {
    if (k == 'w' || k == 'W' || k == K_UP)   { *idx = (*idx + max - 1) % max; return 1; }
    if (k == 's' || k == 'S' || k == K_DOWN) { *idx = (*idx + 1)       % max; return 1; }
    return 0;
}

/* 게임 오버 / 승리 화면에서 동일한 입력 처리 (ENTER=이름입력, ESC=메뉴) */
static void handle_end_input(Game *g, int k) {
    if      (k == K_ENTER) { g->state = STATE_NAME_INPUT; g->nameLen = 0; }
    else if (k == K_ESC)   { g->state = STATE_MENU;       g->menuIndex = 0; }
}

/* 이름 입력 완료 시: 랭킹에 저장 → 랭킹 화면 → 메뉴 복귀 */
static void save_score_and_show_ranking(Game *g) {
    RankEntry e;
    if (g->nameLen == 0) { strcpy(g->nameInput, "PLAYER"); g->nameLen = 6; }
    g->nameInput[g->nameLen] = '\0';
    memset(&e, 0, sizeof(e));
    snprintf(e.name, sizeof(e.name), "%s", g->nameInput);
    e.score = g->score; e.difficulty = g->difficulty; e.character = g->character;
    rank_add(e);
    render_ranking_screen();
    g->state = STATE_MENU; g->menuIndex = 0;
}

/* -------------------------------------------------------------------------
 *  main : 프로그램 진입점 + 상태 머신 루프
 * -------------------------------------------------------------------------
 *  매 프레임 흐름
 *    1) QueryPerformanceCounter 로 dt 계산 (실측 프레임 시간)
 *    2) 현재 game.state 에 해당하는 case 진입
 *    3) "업데이트(있다면) → 렌더 → 입력 처리" 순서 수행
 *    4) Sleep(16) 으로 약 60FPS 유지
 *  종료
 *    - game.state == STATE_QUIT 되면 루프 탈출 → 자원 정리 후 0 반환
 * ------------------------------------------------------------------------- */
int main(void) {
    Game game;
    LARGE_INTEGER freq, last, now;
    float dt;

    srand((unsigned)time(NULL));                /* 매 실행 다른 패턴이 되도록 시드 */
    SetConsoleTitleA("Roguelike Survival");
    render_init();
    game_init(&game);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);

    while (game.state != STATE_QUIT) {
        /* (1) delta time 측정: 프레임 사이 실제 경과 시간(초) */
        QueryPerformanceCounter(&now);
        dt = (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart;
        if (dt > 0.1f) dt = 0.1f;               /* 큰 멈춤 시 한 프레임 텔레포트 방지 */
        last = now;

        switch (game.state) {

        /* ===== 메인 메뉴 ===== */
        case STATE_MENU:
            render_menu(&game); render_present();
            if (_kbhit()) {
                int k = read_key();
                if (!menu_nav_key(k, &game.menuIndex, 3)) {
                    if (k == K_ENTER) {
                        if      (game.menuIndex == 0) { game.state = STATE_DIFFICULTY; game.menuIndex = 1; }
                        else if (game.menuIndex == 1) render_ranking_screen();
                        else                          game.state = STATE_QUIT;
                    } else if (k == K_ESC) game.state = STATE_QUIT;
                }
            }
            Sleep(16); break;

        /* ===== 난이도 선택 ===== */
        case STATE_DIFFICULTY:
            render_difficulty(&game); render_present();
            if (_kbhit()) {
                int k = read_key();
                if (!menu_nav_key(k, &game.menuIndex, 3)) {
                    if      (k == K_ENTER) { game.difficulty = game.menuIndex;
                                             game.state = STATE_CHARACTER; game.menuIndex = 0; }
                    else if (k == K_ESC)   { game.state = STATE_MENU; game.menuIndex = 0; }
                }
            }
            Sleep(16); break;

        /* ===== 캐릭터 선택 ===== */
        case STATE_CHARACTER:
            render_character(&game); render_present();
            if (_kbhit()) {
                int k = read_key();
                if (k=='a'||k=='A'||k=='d'||k=='D'||k==K_LEFT||k==K_RIGHT)
                    game.menuIndex = 1 - game.menuIndex;
                else if (k == K_ENTER) {
                    game.character = game.menuIndex;
                    game_start(&game);           /* 새 게임 데이터 준비 */
                    game.state = STATE_PLAYING;
                }
                else if (k == K_ESC) { game.state = STATE_DIFFICULTY; game.menuIndex = game.difficulty; }
            }
            Sleep(16); break;

        /* ===== 실제 플레이 ===== */
        case STATE_PLAYING:
            game_update(&game, dt);              /* 한 프레임 시뮬레이션 */
            render_play(&game); render_present();
            if (_kbhit()) { int k = read_key();
                if (k == K_ESC) { game.state = STATE_MENU; game.menuIndex = 0; } }
            /* 종료 판정: 최종 보스 처치 = 승리,  HP 0 = 게임 오버 */
            if      (game.boss2Killed)   game.state = STATE_VICTORY;
            else if (!game.player.alive) game.state = STATE_GAMEOVER;
            Sleep(16); break;

        /* ===== 레벨업 카드 (게임 일시정지) ===== */
        case STATE_LEVELUP:
            render_play(&game); render_levelup(&game); render_present();
            if (_kbhit()) {
                int k = read_key();
                if      (k == '1') apply_levelup(&game, 0);
                else if (k == '2') apply_levelup(&game, 1);
                else if (k == '3') apply_levelup(&game, 2);
            }
            Sleep(16); break;

        /* ===== 게임 오버 / 승리 ===== */
        case STATE_GAMEOVER:
            render_gameover(&game); render_present();
            if (_kbhit()) handle_end_input(&game, read_key());
            Sleep(16); break;
        case STATE_VICTORY:
            render_victory(&game); render_present();
            if (_kbhit()) handle_end_input(&game, read_key());
            Sleep(16); break;

        /* ===== 이름 입력 → 랭킹 저장 ===== */
        case STATE_NAME_INPUT:
            render_name_input(&game); render_present();
            if (_kbhit()) {
                int k = read_key();
                if      (k == K_ENTER) save_score_and_show_ranking(&game);
                else if (k == K_ESC)   { game.state = STATE_MENU; game.menuIndex = 0; }
                else if (k == K_BACK)  { if (game.nameLen > 0) game.nameInput[--game.nameLen] = '\0'; }
                else if (game.nameLen < 8 && k < 0x100 && isprint(k))
                    game.nameInput[game.nameLen++] = (char)k;
            }
            Sleep(16); break;
        }
    }

    /* 종료 정리: 동적 할당 메모리 + 콘솔 핸들 반환 + 커서 복원 */
    game_free(&game);
    { CONSOLE_CURSOR_INFO ci = {1, TRUE};
      SetConsoleCursorInfo(hConsole, &ci); CloseHandle(hConsole); }
    return 0;
}
