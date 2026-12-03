/*
 * PONG PIXEL RETRO-HD - KELOMPOK 04 (KELAS C)
 * Game 2D pada Prosesor RISC-V (RV32I) di FPGA Basys 3
 * Fitur: 2P (W/S & UP/DOWN), 60 FPS, Skor VGA + 7-Seg, Replay
 * Mode : ARCADE (4 Stage -> Boss Amaterasu), 1P BOT (KIRI/KANAN + 4 Level), 2P VS
 * Rule : KOMPETISI (11+ + Deuce) & NORMAL (7 poin)
 */

#include <stdint.h>
#include "hal.h"
#include "keys.h"

#ifndef KEY_A
#define KEY_A 'A'
#endif
#ifndef KEY_D
#define KEY_D 'D'
#endif

#define ENABLE_HW_TIMER 0

#define SCREEN_W   160
#define SCREEN_H   120
#define ARENA_TOP  16
#define ARENA_BOT  108

#define PADDLE_W      5
#define PADDLE_H      20
#define PADDLE_H_BIG  36
#define PADDLE_H_TINY 10
#define P1_X          6
#define P2_X          (SCREEN_W - 6 - PADDLE_W)
#define BALL_SZ       4
#define TRAIL_LEN     3
#define IND_SZ        10

#define FP_SHIFT   4
#define BASE_VX    22
#define VX_STEP    3
#define MAX_VX     52
#define FIRE_VX    68
#define MAX_VY     36

#define WIN_SCORE_COMP   11
#define WIN_SCORE_NORM   7
#define WIN_SCORE_ARCADE 5
#define MAX_SCORE_CAP    99
#define SERVE_DELAY      45
#define ARCADE_STAGES    4
#define MODE_COUNT       3
#define BOT_DIFF_COUNT   4
#define SENS_COUNT       4
#define BALL_COL_COUNT   6
#define BALL_SKIN_COUNT  7
#define SKIN_TXT_COUNT   12
#define SKIN_COL_COUNT   8
#define MENU_OPT_CNT     9
#define SKIN_OPT_CNT     9
#define PAUSE_OPT_CNT    6
#define SKILL_COUNT      6
#define SKILL_SLOTS      2

/* Palet RGB332 */
#define COL_BG          0x00
#define COL_NAVY        0x02
#define COL_STEEL       0x2B
#define COL_DARK_GRAY   0x24
#define COL_NET         0x49
#define COL_GRAY        0x92
#define COL_WALL        0xB6
#define COL_WHITE       0xFF
#define COL_P1          0x1F
#define COL_P1_DARK     0x0A
#define COL_BLUE        0x03
#define COL_P2          0xF0
#define COL_GOLD        0xF4
#define COL_YELLOW      0xFC
#define COL_RED         0xE0
#define COL_DARK_RED    0x80
#define COL_GREEN       0x1C
#define COL_DARK_GREEN  0x08
#define COL_MAGENTA     0xE3
#define COL_PURPLE_DARK 0x61

static const char STR_TEAM[] = "KELOMPOK 04 - KELAS C";

typedef enum {
    ST_NONE = 0,
    ST_MENU,
    ST_SKIN,
    ST_CREDITS,
    ST_PLAY,
    ST_STAGE_CLEAR,
    ST_PAUSE,
    ST_GAMEOVER
} state_t;

typedef enum {
    MODE_ARCADE = 0,
    MODE_1P_CPU = 1,
    MODE_2P_VS  = 2
} mode_t;

typedef enum {
    SIDE_LEFT  = 0,
    SIDE_RIGHT = 1
} side_t;

typedef enum {
    RULE_KOMPETISI = 0,
    RULE_NORMAL    = 1
} rule_t;

typedef enum {
    DIFF_EASY   = 0,
    DIFF_NORMAL = 1,
    DIFF_HARD   = 2,
    DIFF_GOD    = 3
} bot_diff_t;

typedef enum {
    BSKIN_ORI       = 0,
    BSKIN_BASKET    = 1,
    BSKIN_SEPAK     = 2,
    BSKIN_TENIS     = 3,
    BSKIN_INDONESIA = 4,
    BSKIN_PELANGI   = 5,
    BSKIN_EMOT      = 6
} ball_skin_id_t;

typedef enum {
    SKILL_NONE     = 0,
    SKILL_FIREBALL = 1,
    SKILL_WALL     = 2,
    SKILL_BIG_PAD  = 3,
    SKILL_FREEZE   = 4,
    SKILL_SHRINK   = 5,
    SKILL_ZIGZAG   = 6
} skill_id_t;

typedef struct {
    const char *name;
    const char *tag;
    uint8_t col;
    uint8_t pad[5];
} skill_info_t;

static const skill_info_t SKILL_INFO[SKILL_COUNT + 1] = {
    { "KOSONG", "---", COL_DARK_GRAY, {0} },
    { "API",    "API", COL_RED,       {0} },
    { "GAWANG", "WAL", COL_GOLD,      {0} },
    { "BESAR",  "BIG", COL_GREEN,     {0} },
    { "BEKU",   "FRZ", COL_P1,        {0} },
    { "KECIL",  "CIL", COL_MAGENTA,   {0} },
    { "ZIGZAG", "ZIG", COL_YELLOW,    {0} }
};

static const char * const BOT_NAMES[BOT_DIFF_COUNT] = {
    "EASY  ", "NORMAL", "HARD  ", "GOD   "
};
static const char * const BOT_SHORT[BOT_DIFF_COUNT] = {
    "ESY", "NRM", "HRD", "BOS"
};
static const uint8_t BOT_COLS[BOT_DIFF_COUNT] = {
    COL_GREEN, COL_P2, COL_MAGENTA, COL_RED
};

typedef struct {
    const char *label;
    const char *vert;
    uint8_t type;   /* 0=bevel, 1=huruf, 2=simbol */
    uint8_t sym_id; /* 1=bintang, 2=hati, 3=petir */
    uint8_t pad[6];
} paddle_motif_t;

static const paddle_motif_t PADDLE_MOTIFS[SKIN_TXT_COUNT] = {
    { "Ori",     "",     0, 0, {0} },
    { "ADIT   ", "ADIT", 1, 0, {0} },
    { "AKBAR  ", "ABAR", 1, 0, {0} },
    { "DANANG ", "DANG", 1, 0, {0} },
    { "DENTA  ", "DNT",  1, 0, {0} },
    { "NAURA  ", "NAUR", 1, 0, {0} },
    { "RONALDO", "CR7",  1, 0, {0} },
    { "MESSI  ", "M10",  1, 0, {0} },
    { "HIHU   ", "NINU", 1, 0, {0} },
    { "BINTANG", "",     2, 1, {0} },
    { "HATI   ", "",     2, 2, {0} },
    { "PETIR  ", "",     2, 3, {0} }
};

typedef struct {
    const char *name;
    uint8_t col;
    uint8_t dark_col;
    uint8_t pad[2];
} skin_col_t;

static const skin_col_t SKIN_COLS[SKIN_COL_COUNT] = {
    { "CYAN  ", COL_P1,      COL_P1_DARK,     {0} },
    { "ORANYE", COL_P2,      COL_RED,         {0} },
    { "MERAH ", COL_RED,     COL_DARK_RED,    {0} },
    { "HIJAU ", COL_GREEN,   COL_DARK_GREEN,  {0} },
    { "BIRU  ", COL_BLUE,    COL_P1,          {0} },
    { "PINK  ", COL_MAGENTA, COL_PURPLE_DARK, {0} },
    { "PUTIH ", COL_WHITE,   COL_GRAY,        {0} },
    { "HITAM ", COL_BG,      COL_NET,         {0} }
};

typedef struct {
    const char *name;
    uint8_t id;
    uint8_t pad[3];
} ball_skin_t;

static const ball_skin_t BALL_SKINS[BALL_SKIN_COUNT] = {
    { "ORI    ", BSKIN_ORI,       {0} },
    { "BASKET ", BSKIN_BASKET,    {0} },
    { "SEPAK  ", BSKIN_SEPAK,     {0} },
    { "TENIS  ", BSKIN_TENIS,     {0} },
    { "INDO   ", BSKIN_INDONESIA, {0} },
    { "PELANGI", BSKIN_PELANGI,   {0} },
    { "EMOT   ", BSKIN_EMOT,      {0} }
};

typedef struct {
    const char *name;
    uint8_t core;
    uint8_t mid;
    uint8_t dim;
    uint8_t pad;
} ball_pal_t;

static const ball_pal_t BALL_PAL[BALL_COL_COUNT] = {
    { "KUNING", 0xFC, 0xB4, 0x68, 0 },
    { "HIJAU ", 0x1C, 0x14, 0x08, 0 },
    { "MERAH ", 0xE0, 0xA0, 0x60, 0 },
    { "CYAN  ", 0x1F, 0x16, 0x09, 0 },
    { "PINK  ", 0xE3, 0xA2, 0x61, 0 },
    { "PUTIH ", 0xFF, 0x92, 0x49, 0 }
};

static const int SENS_SPEEDS[SENS_COUNT] = { 20, 32, 44, 56 };
static const char * const SENS_NAMES[SENS_COUNT] = {
    "LAMBAT", "NORMAL", "CEPAT ", "TURBO "
};

typedef struct {
    state_t  state;
    mode_t   mode;
    side_t   player_side;
    rule_t   rule;
    int      bot_diff;
    int      arcade_stage;
    int      sens_idx;

    int      p1_motif;
    int      p1_bg_col;
    int      p1_fg_col;
    int      p2_motif;
    int      p2_bg_col;
    int      p2_fg_col;
    int      ball_skin;
    int      ball_col_idx;

    int      menu_idx;
    int      skin_idx;
    int      pause_idx;

    int      score1;
    int      score2;
    int      win_target;
    int      winner;

    int      p1_yf;
    int      p2_yf;
    int      p1_y;
    int      p2_y;
    int      p1_flash;
    int      p2_flash;

    int      bx;
    int      by;
    int      vx;
    int      vy;

    int      trail_x[TRAIL_LEN];
    int      trail_y[TRAIL_LEN];
    int      trail_len;

    int      last_hitter;
    int      p1_slots[SKILL_SLOTS];
    int      p2_slots[SKILL_SLOTS];
    int      ind_active;
    int      ind_x;
    int      ind_y;
    int      ind_timer;

    int      fire_active;
    int      zigzag_timer;
    int      p1_wall_timer;
    int      p2_wall_timer;
    int      p1_freeze_timer;
    int      p2_freeze_timer;
    int      p1_size_mod;
    int      p1_size_timer;
    int      p2_size_mod;
    int      p2_size_timer;
    int      skill_banner_timer;
    int      skill_banner_who;
    int      skill_banner_id;

    int      serve_timer;
    int      score_flash;
    int      rally;
    uint32_t tick;
    uint32_t update_cycles;

    int      in_p1_up;
    int      in_p1_dn;
    int      in_p2_up;
    int      in_p2_dn;
} game_t;

typedef struct {
    state_t last_state;
    mode_t  last_mode;
    side_t  last_side;
    rule_t  last_rule;
    int     last_bot_diff;
    int     last_sens;
    int     last_ball_skin;
    int     last_ball_col;
    int     last_menu_idx;
    int     last_skin_idx;
    int     last_p1_motif;
    int     last_p1_bg;
    int     last_p1_fg;
    int     last_p2_motif;
    int     last_p2_bg;
    int     last_p2_fg;
    int     last_pause_idx;
    int     last_s1;
    int     last_s2;
    int     last_target;
    int     last_p1_s0;
    int     last_p1_s1;
    int     last_p2_s0;
    int     last_p2_s1;
    int     bx;
    int     by;
    int     p1_y;
    int     p2_y;
    int     p1_h;
    int     p2_h;
    int     p1_wall_on;
    int     p2_wall_on;
    int     ind_visible;
    int     ind_x;
    int     ind_y;
    int     banner_visible;
    int     banner_x;
    int     banner_y;
    int     ball_visible;
    int     trail_x[TRAIL_LEN];
    int     trail_y[TRAIL_LEN];
    int     trail_count;
} render_t;

/* ---------- Utilitas ---------- */

static int iclamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int cycle_val(int cur, int delta, int count) {
    cur += delta;
    if (cur < 0) return count - 1;
    if (cur >= count) return 0;
    return cur;
}

static int is_cpu_match(const game_t *g) {
    return (g->mode == MODE_ARCADE) || (g->mode == MODE_1P_CPU);
}

static int get_p1_height(const game_t *g) {
    if (g->p1_size_mod > 0) return PADDLE_H_BIG;
    if (g->p1_size_mod < 0) return PADDLE_H_TINY;
    return PADDLE_H;
}

static int get_p2_height(const game_t *g) {
    if (g->p2_size_mod > 0) return PADDLE_H_BIG;
    if (g->p2_size_mod < 0) return PADDLE_H_TINY;
    return PADDLE_H;
}

static int pick_random_skill(void) {
    uint16_t r = rand16() & 7u;
    if (r >= SKILL_COUNT) r -= SKILL_COUNT;
    return (int)r + 1;
}

static void spawn_skill_indicator(game_t *g) {
    g->ind_x = 44 + (int)(rand16() & 63u);
    g->ind_y = 28 + (int)(rand16() & 61u);
    g->ind_active = 1;
}

static void store_player_skill(game_t *g, int side, int skill_id) {
    int *slots = (side == 1) ? g->p1_slots : g->p2_slots;
    if (slots[0] == SKILL_NONE) {
        slots[0] = skill_id;
    } else if (slots[1] == SKILL_NONE) {
        slots[1] = skill_id;
    } else {
        slots[0] = slots[1];
        slots[1] = skill_id;
    }
    g->skill_banner_who = side;
    g->skill_banner_id = skill_id;
    g->skill_banner_timer = 75;
}

static void activate_player_skill(game_t *g, int side, int slot_idx) {
    int *slots = (side == 1) ? g->p1_slots : g->p2_slots;
    int sk = slots[slot_idx];
    if (sk == SKILL_NONE) return;
    slots[slot_idx] = SKILL_NONE;

    if (sk == SKILL_FIREBALL) {
        g->fire_active = 1;
        if (side == 1 && g->vx > 0 && g->vx < FIRE_VX) g->vx = FIRE_VX;
        else if (side == 2 && g->vx < 0 && g->vx > -FIRE_VX) g->vx = -FIRE_VX;
    } else if (sk == SKILL_WALL) {
        if (side == 1) g->p1_wall_timer = 300;
        else g->p2_wall_timer = 300;
    } else if (sk == SKILL_BIG_PAD) {
        if (side == 1) { g->p1_size_mod = 1; g->p1_size_timer = 360; }
        else { g->p2_size_mod = 1; g->p2_size_timer = 360; }
    } else if (sk == SKILL_FREEZE) {
        if (side == 1) g->p2_freeze_timer = 150;
        else g->p1_freeze_timer = 150;
    } else if (sk == SKILL_SHRINK) {
        if (side == 1) { g->p2_size_mod = -1; g->p2_size_timer = 360; }
        else { g->p1_size_mod = -1; g->p1_size_timer = 360; }
    } else if (sk == SKILL_ZIGZAG) {
        g->zigzag_timer = 240;
        if (g->vy > -18 && g->vy < 18) g->vy = (g->vy >= 0) ? 22 : -22;
    }
}

static uint32_t timer_read(void) {
#if defined(__riscv) && (ENABLE_HW_TIMER == 1)
    return *(volatile uint32_t *)0x20000020u;
#else
    return 0u;
#endif
}

static void draw_text_center(int y, const char *s, uint8_t col) {
    fb_text((SCREEN_W - fb_text_width(s, 1)) >> 1, y, s, col);
}

static void draw_text_big_center(int y, const char *s, uint8_t col, int scale) {
    fb_text_big((SCREEN_W - fb_text_width(s, scale)) >> 1, y, s, col, scale);
}

/* ---------- I/O Papan & Alur Game ---------- */

static void update_board_io(const game_t *g) {
    if (sw_read() & 1u) {
        seg7_hex((uint16_t)(g->update_cycles & 0xFFFFu));
    } else {
        score_show(g->score1, g->score2);
    }

    if (g->score_flash > 0) {
        led_set((g->score_flash & 4) ? 0xFFFFu : 0x0000u);
    } else {
        uint16_t leds = 0u;
        int is_deuce = (g->mode != MODE_ARCADE && g->rule == RULE_KOMPETISI && g->win_target > WIN_SCORE_COMP);
        int i;
        for (i = 0; i < g->score1 && i < 7; i++) leds |= (uint16_t)(1u << (15 - i));
        for (i = 0; i < g->score2 && i < 7; i++) leds |= (uint16_t)(1u << i);
        if (g->score1 >= (g->win_target - 1) || is_deuce) leds |= (uint16_t)(1u << 8);
        if (g->score2 >= (g->win_target - 1) || is_deuce) leds |= (uint16_t)(1u << 7);
        led_set(leds);
    }
}

static void reset_ball(game_t *g, int dir_right) {
    uint16_t r = rand16();
    int init_vy = 10 + (int)(r & 7u);

    g->bx = ((SCREEN_W - BALL_SZ) >> 1) << FP_SHIFT;
    g->by = (ARENA_TOP + (((ARENA_BOT - ARENA_TOP) - BALL_SZ) >> 1)) << FP_SHIFT;
    g->vx = dir_right ? BASE_VX : -BASE_VX;
    g->vy = (r & 8u) ? init_vy : -init_vy;
    g->serve_timer = SERVE_DELAY;
    g->rally = 0;
    g->trail_len = 0;
    g->last_hitter = 0;
    g->fire_active = 0;
    g->zigzag_timer = 0;
}

static void start_match(game_t *g, int reset_arcade_stage) {
    int center_p = ARENA_TOP + (((ARENA_BOT - ARENA_TOP) - PADDLE_H) >> 1);
    if (g->mode == MODE_ARCADE) {
        if (reset_arcade_stage) g->arcade_stage = 0;
        g->bot_diff = g->arcade_stage;
        g->win_target = WIN_SCORE_ARCADE;
    } else {
        g->win_target = (g->rule == RULE_KOMPETISI) ? WIN_SCORE_COMP : WIN_SCORE_NORM;
    }

    g->score1 = 0;
    g->score2 = 0;
    g->winner = 0;
    g->p1_y = center_p;
    g->p2_y = center_p;
    g->p1_yf = center_p << FP_SHIFT;
    g->p2_yf = center_p << FP_SHIFT;
    g->p1_flash = 0;
    g->p2_flash = 0;
    g->score_flash = 0;
    g->pause_idx = 0;

    g->p1_slots[0] = SKILL_NONE;
    g->p1_slots[1] = SKILL_NONE;
    g->p2_slots[0] = SKILL_NONE;
    g->p2_slots[1] = SKILL_NONE;
    g->ind_active = 0;
    g->ind_timer = 75;
    g->p1_wall_timer = 0;
    g->p2_wall_timer = 0;
    g->p1_freeze_timer = 0;
    g->p2_freeze_timer = 0;
    g->p1_size_mod = 0;
    g->p1_size_timer = 0;
    g->p2_size_mod = 0;
    g->p2_size_timer = 0;
    g->skill_banner_timer = 0;
    g->skill_banner_who = 0;
    g->skill_banner_id = SKILL_NONE;

    reset_ball(g, (int)(rand16() & 1u));
    g->state = ST_PLAY;
}

static void game_init(game_t *g) {
    g->state = ST_MENU;
    g->mode = MODE_ARCADE;
    g->player_side = SIDE_LEFT;
    g->rule = RULE_KOMPETISI;
    g->bot_diff = DIFF_NORMAL;
    g->arcade_stage = 0;
    g->sens_idx = 1;

    g->p1_motif = 0;
    g->p1_bg_col = 0;
    g->p1_fg_col = 6;
    g->p2_motif = 0;
    g->p2_bg_col = 5;
    g->p2_fg_col = 6;
    g->ball_skin = BSKIN_ORI;
    g->ball_col_idx = 0;

    g->menu_idx = 0;
    g->skin_idx = 0;
    g->pause_idx = 0;

    g->score1 = 0;
    g->score2 = 0;
    g->win_target = WIN_SCORE_ARCADE;
    g->winner = 0;
    g->p1_y = 52;
    g->p2_y = 52;
    g->p1_yf = 52 << FP_SHIFT;
    g->p2_yf = 52 << FP_SHIFT;
    g->p1_flash = 0;
    g->p2_flash = 0;
    g->bx = 78 << FP_SHIFT;
    g->by = 60 << FP_SHIFT;
    g->vx = BASE_VX;
    g->vy = 12;
    g->trail_len = 0;

    g->last_hitter = 0;
    g->p1_slots[0] = SKILL_NONE;
    g->p1_slots[1] = SKILL_NONE;
    g->p2_slots[0] = SKILL_NONE;
    g->p2_slots[1] = SKILL_NONE;
    g->ind_active = 0;
    g->ind_x = 75;
    g->ind_y = 57;
    g->ind_timer = 75;
    g->fire_active = 0;
    g->zigzag_timer = 0;
    g->p1_wall_timer = 0;
    g->p2_wall_timer = 0;
    g->p1_freeze_timer = 0;
    g->p2_freeze_timer = 0;
    g->p1_size_mod = 0;
    g->p1_size_timer = 0;
    g->p2_size_mod = 0;
    g->p2_size_timer = 0;
    g->skill_banner_timer = 0;
    g->skill_banner_who = 0;
    g->skill_banner_id = SKILL_NONE;

    g->serve_timer = 0;
    g->score_flash = 0;
    g->rally = 0;
    g->tick = 0;
    g->update_cycles = 0;
    g->in_p1_up = 0;
    g->in_p1_dn = 0;
    g->in_p2_up = 0;
    g->in_p2_dn = 0;
    update_board_io(g);
}

static void apply_menu_change(game_t *g, int idx, int dir) {
    if (idx == 0) g->mode = (mode_t)cycle_val((int)g->mode, dir, MODE_COUNT);
    else if (idx == 1 && is_cpu_match(g)) g->player_side = (g->player_side == SIDE_LEFT) ? SIDE_RIGHT : SIDE_LEFT;
    else if (idx == 2 && g->mode != MODE_ARCADE) g->rule = (g->rule == RULE_KOMPETISI) ? RULE_NORMAL : RULE_KOMPETISI;
    else if (idx == 3 && g->mode == MODE_1P_CPU) g->bot_diff = cycle_val(g->bot_diff, dir, BOT_DIFF_COUNT);
    else if (idx == 4) g->sens_idx = cycle_val(g->sens_idx, dir, SENS_COUNT);
    else if (idx == 5) g->ball_skin = cycle_val(g->ball_skin, dir, BALL_SKIN_COUNT);
}

static void apply_skin_change(game_t *g, int idx, int dir) {
    if (idx == 0) g->p1_motif = cycle_val(g->p1_motif, dir, SKIN_TXT_COUNT);
    else if (idx == 1) g->p1_bg_col = cycle_val(g->p1_bg_col, dir, SKIN_COL_COUNT);
    else if (idx == 2) g->p1_fg_col = cycle_val(g->p1_fg_col, dir, SKIN_COL_COUNT);
    else if (idx == 3) g->p2_motif = cycle_val(g->p2_motif, dir, SKIN_TXT_COUNT);
    else if (idx == 4) g->p2_bg_col = cycle_val(g->p2_bg_col, dir, SKIN_COL_COUNT);
    else if (idx == 5) g->p2_fg_col = cycle_val(g->p2_fg_col, dir, SKIN_COL_COUNT);
    else if (idx == 6) g->ball_skin = cycle_val(g->ball_skin, dir, BALL_SKIN_COUNT);
    else if (idx == 7) g->ball_col_idx = cycle_val(g->ball_col_idx, dir, BALL_COL_COUNT);
}

static void game_input(game_t *g) {
    if (g->state == ST_MENU) {
        int dir = 0;
        if (key_pressed(KEY_UP) || key_pressed(KEY_W))
            g->menu_idx = cycle_val(g->menu_idx, -1, MENU_OPT_CNT);
        else if (key_pressed(KEY_DOWN) || key_pressed(KEY_S))
            g->menu_idx = cycle_val(g->menu_idx, 1, MENU_OPT_CNT);

        if (key_pressed(KEY_LEFT) || key_pressed(KEY_A)) dir = -1;
        if (key_pressed(KEY_RIGHT) || key_pressed(KEY_D)) dir = 1;
        if (dir != 0) apply_menu_change(g, g->menu_idx, dir);

        if (key_pressed(KEY_ENTER)) {
            if (g->menu_idx <= 5) apply_menu_change(g, g->menu_idx, 1);
            else if (g->menu_idx == 6) start_match(g, 1);
            else if (g->menu_idx == 7) { g->skin_idx = 0; g->state = ST_SKIN; }
            else g->state = ST_CREDITS;
        } else if (key_pressed(KEY_SPACE)) {
            start_match(g, 1);
        }
        return;
    }

    if (g->state == ST_SKIN) {
        int dir = 0;
        if (key_pressed(KEY_UP) || key_pressed(KEY_W))
            g->skin_idx = cycle_val(g->skin_idx, -1, SKIN_OPT_CNT);
        else if (key_pressed(KEY_DOWN) || key_pressed(KEY_S))
            g->skin_idx = cycle_val(g->skin_idx, 1, SKIN_OPT_CNT);

        if (key_pressed(KEY_LEFT) || key_pressed(KEY_A)) dir = -1;
        if (key_pressed(KEY_RIGHT) || key_pressed(KEY_D)) dir = 1;
        if (dir != 0) apply_skin_change(g, g->skin_idx, dir);

        if (key_pressed(KEY_ENTER)) {
            if (g->skin_idx == 8) g->state = ST_MENU;
            else apply_skin_change(g, g->skin_idx, 1);
        } else if (key_pressed(KEY_SPACE)) {
            g->state = ST_MENU;
        }
        return;
    }

    if (g->state == ST_CREDITS) {
        if (key_pressed(KEY_ENTER) || key_pressed(KEY_SPACE)) g->state = ST_MENU;
        return;
    }

    if (g->state == ST_STAGE_CLEAR) {
        if (key_pressed(KEY_ENTER)) { g->arcade_stage++; start_match(g, 0); }
        else if (key_pressed(KEY_SPACE)) g->state = ST_MENU;
        return;
    }

    if (g->state == ST_PLAY) {
        if (key_pressed(KEY_P) || key_pressed(KEY_ENTER)) {
            g->pause_idx = 0;
            g->in_p1_up = g->in_p1_dn = g->in_p2_up = g->in_p2_dn = 0;
            g->state = ST_PAUSE;
            return;
        }

        if (!is_cpu_match(g)) {
            if (key_pressed(KEY_A)) activate_player_skill(g, 1, 0);
            if (key_pressed(KEY_D)) activate_player_skill(g, 1, 1);
            if (key_pressed(KEY_LEFT)) activate_player_skill(g, 2, 0);
            if (key_pressed(KEY_RIGHT)) activate_player_skill(g, 2, 1);
            g->in_p1_up = key_down(KEY_W);
            g->in_p1_dn = key_down(KEY_S);
            g->in_p2_up = key_down(KEY_UP);
            g->in_p2_dn = key_down(KEY_DOWN);
        } else if (g->player_side == SIDE_LEFT) {
            if (key_pressed(KEY_A)) activate_player_skill(g, 1, 0);
            if (key_pressed(KEY_D)) activate_player_skill(g, 1, 1);
            g->in_p1_up = key_down(KEY_W);
            g->in_p1_dn = key_down(KEY_S);
            g->in_p2_up = g->in_p2_dn = 0;
        } else {
            if (key_pressed(KEY_LEFT)) activate_player_skill(g, 2, 0);
            if (key_pressed(KEY_RIGHT)) activate_player_skill(g, 2, 1);
            g->in_p1_up = g->in_p1_dn = 0;
            g->in_p2_up = key_down(KEY_UP);
            g->in_p2_dn = key_down(KEY_DOWN);
        }
        return;
    }

    if (g->state == ST_PAUSE) {
        int dir = 0;
        if (key_pressed(KEY_P)) { g->state = ST_PLAY; return; }
        if (key_pressed(KEY_UP) || key_pressed(KEY_W))
            g->pause_idx = cycle_val(g->pause_idx, -1, PAUSE_OPT_CNT);
        else if (key_pressed(KEY_DOWN) || key_pressed(KEY_S))
            g->pause_idx = cycle_val(g->pause_idx, 1, PAUSE_OPT_CNT);

        if (key_pressed(KEY_LEFT) || key_pressed(KEY_A)) dir = -1;
        if (key_pressed(KEY_RIGHT) || key_pressed(KEY_D)) dir = 1;

        if (dir != 0) {
            if (g->pause_idx == 1 && g->mode == MODE_1P_CPU) g->bot_diff = cycle_val(g->bot_diff, dir, BOT_DIFF_COUNT);
            else if (g->pause_idx == 2) g->sens_idx = cycle_val(g->sens_idx, dir, SENS_COUNT);
            else if (g->pause_idx == 3) g->ball_skin = cycle_val(g->ball_skin, dir, BALL_SKIN_COUNT);
        }

        if (key_pressed(KEY_ENTER)) {
            if (g->pause_idx == 0) g->state = ST_PLAY;
            else if (g->pause_idx == 1 && g->mode == MODE_1P_CPU) g->bot_diff = cycle_val(g->bot_diff, 1, BOT_DIFF_COUNT);
            else if (g->pause_idx == 2) g->sens_idx = cycle_val(g->sens_idx, 1, SENS_COUNT);
            else if (g->pause_idx == 3) g->ball_skin = cycle_val(g->ball_skin, 1, BALL_SKIN_COUNT);
            else if (g->pause_idx == 4) start_match(g, 0);
            else g->state = ST_MENU;
        } else if (key_pressed(KEY_SPACE)) {
            g->state = ST_MENU;
        }
        return;
    }

    if (g->state == ST_GAMEOVER) {
        if (key_pressed(KEY_ENTER)) {
            int human_won = is_cpu_match(g) &&
                            ((g->player_side == SIDE_LEFT && g->winner == 1) ||
                             (g->player_side == SIDE_RIGHT && g->winner == 2));
            int reset_stg = (g->mode == MODE_ARCADE && human_won && g->arcade_stage >= (ARCADE_STAGES - 1));
            start_match(g, reset_stg);
        } else if (key_pressed(KEY_SPACE)) {
            g->state = ST_MENU;
        }
    }
}

static int predict_ball_landing_cy(const game_t *g, int bot_side) {
    int sim_x = g->bx, sim_y = g->by, sim_vy = g->vy;
    int min_by = ARENA_TOP << FP_SHIFT, max_by = (ARENA_BOT - BALL_SZ) << FP_SHIFT;
    int guard = 0;

    while (guard < 160) {
        if (bot_side == 2 && ((sim_x >> FP_SHIFT) + BALL_SZ) >= P2_X) break;
        if (bot_side != 2 && (sim_x >> FP_SHIFT) <= (P1_X + PADDLE_W)) break;
        sim_x += g->vx;
        sim_y += sim_vy;
        if (sim_y < min_by) { sim_y = min_by; sim_vy = -sim_vy; }
        else if (sim_y > max_by) { sim_y = max_by; sim_vy = -sim_vy; }
        guard++;
    }
    return (sim_y >> FP_SHIFT) + (BALL_SZ >> 1);
}

static void update_cpu_paddle(game_t *g, int bot_side) {
    int bot_h = (bot_side == 1) ? get_p1_height(g) : get_p2_height(g);
    int opp_h = (bot_side == 1) ? get_p2_height(g) : get_p1_height(g);
    int opp_y = (bot_side == 1) ? g->p2_y : g->p1_y;
    int *bot_slots = (bot_side == 1) ? g->p1_slots : g->p2_slots;
    int *bot_yf = (bot_side == 1) ? &g->p1_yf : &g->p2_yf;

    int arena_mid = ARENA_TOP + ((ARENA_BOT - ARENA_TOP) >> 1);
    int bx_px = g->bx >> FP_SHIFT;
    int ball_cy = (g->by >> FP_SHIFT) + (BALL_SZ >> 1);
    int ball_coming = (bot_side == 2) ? (g->vx > 0) : (g->vx < 0);
    int dist_opp_to_bot = (bot_side == 2) ? bx_px : (SCREEN_W - bx_px);
    int target_cy = arena_mid, bot_spd = 30, target_yf, diff_yf;

    if (g->serve_timer == 0) {
        int s;
        for (s = 0; s < SKILL_SLOTS; s++) {
            int sk = bot_slots[s];
            if (sk == SKILL_NONE) continue;
            if (g->bot_diff == DIFF_EASY && (g->tick & 127u) != 0u) continue;
            if (g->bot_diff == DIFF_NORMAL && (g->tick & 31u) != 0u) continue;
            if ((sk == SKILL_WALL || sk == SKILL_BIG_PAD) && ball_coming && dist_opp_to_bot > 95) {
                activate_player_skill(g, bot_side, s); break;
            } else if ((sk == SKILL_FIREBALL || sk == SKILL_FREEZE || sk == SKILL_SHRINK || sk == SKILL_ZIGZAG) &&
                       !ball_coming && dist_opp_to_bot < 120) {
                activate_player_skill(g, bot_side, s); break;
            }
        }
    }

    if (g->bot_diff == DIFF_EASY) {
        if ((g->tick & 3u) == 0u) return;
        bot_spd = (ball_coming && dist_opp_to_bot > 78) ? 24 : 12;
        target_cy = (ball_coming && dist_opp_to_bot > 78) ? (ball_cy + ((int)((g->tick >> 4) & 3u)) - 1) : arena_mid;
    } else if (g->bot_diff == DIFF_NORMAL) {
        if ((g->tick & 3u) == 0u) return;
        bot_spd = (ball_coming && dist_opp_to_bot > 68) ? 30 : 14;
        target_cy = (ball_coming && dist_opp_to_bot > 68) ? (ball_cy + (((g->tick >> 5) & 1u) ? 1 : -1)) : arena_mid;
    } else if (g->bot_diff == DIFF_HARD) {
        bot_spd = 46;
        if (ball_coming) {
            int land_cy = predict_ball_landing_cy(g, bot_side);
            int opp_cy = opp_y + (opp_h >> 1);
            target_cy = (opp_cy < arena_mid) ? (land_cy - 4) : (land_cy + 4);
        }
    } else {
        bot_spd = 64;
        if (ball_coming) {
            int land_cy = predict_ball_landing_cy(g, bot_side);
            int opp_cy = opp_y + (opp_h >> 1);
            target_cy = (opp_cy < arena_mid) ? (land_cy - 7) : (land_cy + 7);
        } else {
            target_cy = arena_mid + ((ball_cy - arena_mid) >> 1);
        }
    }

    target_yf = (target_cy - (bot_h >> 1)) << FP_SHIFT;
    diff_yf = target_yf - (*bot_yf);
    if (diff_yf > bot_spd) *bot_yf += bot_spd;
    else if (diff_yf < -bot_spd) *bot_yf -= bot_spd;
    else *bot_yf = target_yf;
}

static void push_ball_trail(game_t *g, int px, int py) {
    int i;
    for (i = TRAIL_LEN - 1; i > 0; i--) {
        g->trail_x[i] = g->trail_x[i - 1];
        g->trail_y[i] = g->trail_y[i - 1];
    }
    g->trail_x[0] = px;
    g->trail_y[0] = py;
    if (g->trail_len < TRAIL_LEN) g->trail_len++;
}

static void handle_goal_scored(game_t *g, int scorer_side) {
    int pts = g->fire_active ? 2 : 1;
    int dir_right = (scorer_side == 1) ? 1 : 0;
    int human_side = (g->player_side == SIDE_LEFT) ? 1 : 2;

    if (scorer_side == 1) {
        g->score1 += pts;
        if (g->score1 > MAX_SCORE_CAP) g->score1 = MAX_SCORE_CAP;
    } else {
        g->score2 += pts;
        if (g->score2 > MAX_SCORE_CAP) g->score2 = MAX_SCORE_CAP;
    }
    g->score_flash = 16;

    if (g->mode == MODE_ARCADE) {
        int s_win = (scorer_side == 1) ? g->score1 : g->score2;
        if (s_win >= WIN_SCORE_ARCADE) {
            g->winner = scorer_side;
            g->state = (scorer_side == human_side && g->arcade_stage < (ARCADE_STAGES - 1)) ? ST_STAGE_CLEAR : ST_GAMEOVER;
        } else {
            reset_ball(g, dir_right);
        }
        return;
    }

    if (g->rule == RULE_NORMAL) {
        int s_win = (scorer_side == 1) ? g->score1 : g->score2;
        if (s_win >= WIN_SCORE_NORM) { g->winner = scorer_side; g->state = ST_GAMEOVER; }
        else reset_ball(g, dir_right);
    } else {
        int s_win = (scorer_side == 1) ? g->score1 : g->score2;
        int s_los = (scorer_side == 1) ? g->score2 : g->score1;
        if (s_win >= g->win_target) {
            if ((s_win - s_los) >= 2 || s_win >= MAX_SCORE_CAP) { g->winner = scorer_side; g->state = ST_GAMEOVER; }
            else { g->win_target = s_win + 1; reset_ball(g, dir_right); }
        } else {
            reset_ball(g, dir_right);
        }
    }
}

static void game_update(game_t *g) {
    uint32_t t0 = timer_read();
    int p1_h, p2_h, min_yf = ARENA_TOP << FP_SHIFT, max_yf1, max_yf2;
    int pad_spd = SENS_SPEEDS[g->sens_idx];
    g->tick++;

    if (g->state != ST_PLAY) {
        update_board_io(g);
        g->update_cycles = timer_read() - t0;
        return;
    }

    if (g->p1_flash > 0) g->p1_flash--;
    if (g->p2_flash > 0) g->p2_flash--;
    if (g->score_flash > 0) g->score_flash--;
    if (g->skill_banner_timer > 0) g->skill_banner_timer--;
    if (g->p1_wall_timer > 0) g->p1_wall_timer--;
    if (g->p2_wall_timer > 0) g->p2_wall_timer--;
    if (g->p1_freeze_timer > 0) g->p1_freeze_timer--;
    if (g->p2_freeze_timer > 0) g->p2_freeze_timer--;
    if (g->zigzag_timer > 0) g->zigzag_timer--;

    if (g->p1_size_timer > 0 && --g->p1_size_timer == 0) g->p1_size_mod = 0;
    if (g->p2_size_timer > 0 && --g->p2_size_timer == 0) g->p2_size_mod = 0;

    p1_h = get_p1_height(g);
    p2_h = get_p2_height(g);
    max_yf1 = (ARENA_BOT - p1_h) << FP_SHIFT;
    max_yf2 = (ARENA_BOT - p2_h) << FP_SHIFT;

    if (g->p1_freeze_timer == 0) {
        if (is_cpu_match(g) && g->player_side == SIDE_RIGHT) update_cpu_paddle(g, 1);
        else {
            if (g->in_p1_up) g->p1_yf -= pad_spd;
            if (g->in_p1_dn) g->p1_yf += pad_spd;
        }
    }
    g->p1_yf = iclamp(g->p1_yf, min_yf, max_yf1);
    g->p1_y = g->p1_yf >> FP_SHIFT;

    if (g->p2_freeze_timer == 0) {
        if (is_cpu_match(g) && g->player_side == SIDE_LEFT) update_cpu_paddle(g, 2);
        else {
            if (g->in_p2_up) g->p2_yf -= pad_spd;
            if (g->in_p2_dn) g->p2_yf += pad_spd;
        }
    }
    g->p2_yf = iclamp(g->p2_yf, min_yf, max_yf2);
    g->p2_y = g->p2_yf >> FP_SHIFT;

    if (g->serve_timer > 0) {
        g->serve_timer--;
        update_board_io(g);
        g->update_cycles = timer_read() - t0;
        return;
    }

    if (!g->ind_active) {
        if (g->ind_timer > 0) g->ind_timer--;
        else spawn_skill_indicator(g);
    }

    if (g->zigzag_timer > 0 && ((g->tick & 15u) == 0u)) g->vy = -g->vy;
    if ((g->tick & 1u) == 0u) push_ball_trail(g, g->bx >> FP_SHIFT, g->by >> FP_SHIFT);

    g->bx += g->vx;
    g->by += g->vy;

    if (g->by < (ARENA_TOP << FP_SHIFT)) { g->by = ARENA_TOP << FP_SHIFT; g->vy = -g->vy; }
    else if (g->by > ((ARENA_BOT - BALL_SZ) << FP_SHIFT)) { g->by = (ARENA_BOT - BALL_SZ) << FP_SHIFT; g->vy = -g->vy; }

    int bx = g->bx >> FP_SHIFT;
    int by = g->by >> FP_SHIFT;

    if (g->ind_active && g->last_hitter != 0 &&
        (bx + BALL_SZ) >= g->ind_x && bx <= (g->ind_x + IND_SZ) &&
        (by + BALL_SZ) >= g->ind_y && by <= (g->ind_y + IND_SZ)) {
        store_player_skill(g, g->last_hitter, pick_random_skill());
        g->ind_active = 0;
        g->ind_timer = 180;
    }

    if (g->vx < 0 && bx >= P1_X && bx <= (P1_X + PADDLE_W) &&
        (by + BALL_SZ) >= g->p1_y && by <= (g->p1_y + p1_h)) {
        int spd = -g->vx + VX_STEP;
        g->bx = (P1_X + PADDLE_W) << FP_SHIFT;
        g->vx = g->fire_active ? FIRE_VX : ((spd > MAX_VX) ? MAX_VX : spd);
        int diff = (by + (BALL_SZ >> 1)) - (g->p1_y + (p1_h >> 1));
        int nvy = (diff << 1) + diff;
        if (nvy == 0) nvy = (rand16() & 1u) ? 6 : -6;
        g->vy = iclamp(nvy, -MAX_VY, MAX_VY);
        g->p1_flash = 8; g->last_hitter = 1; g->rally++;
    }

    if (g->vx > 0 && (bx + BALL_SZ) >= P2_X && (bx + BALL_SZ) <= (P2_X + PADDLE_W) &&
        (by + BALL_SZ) >= g->p2_y && by <= (g->p2_y + p2_h)) {
        int spd = g->vx + VX_STEP;
        g->bx = (P2_X - BALL_SZ) << FP_SHIFT;
        g->vx = g->fire_active ? -FIRE_VX : -((spd > MAX_VX) ? MAX_VX : spd);
        int diff = (by + (BALL_SZ >> 1)) - (g->p2_y + (p2_h >> 1));
        int nvy = (diff << 1) + diff;
        if (nvy == 0) nvy = (rand16() & 1u) ? 6 : -6;
        g->vy = iclamp(nvy, -MAX_VY, MAX_VY);
        g->p2_flash = 8; g->last_hitter = 2; g->rally++;
    }

    if (g->p1_wall_timer > 0 && g->vx < 0 && g->bx <= (3 << FP_SHIFT)) {
        g->bx = 3 << FP_SHIFT; g->vx = -g->vx; g->last_hitter = 1;
    }
    if (g->p2_wall_timer > 0 && g->vx > 0 && g->bx >= ((SCREEN_W - 3 - BALL_SZ) << FP_SHIFT)) {
        g->bx = (SCREEN_W - 3 - BALL_SZ) << FP_SHIFT; g->vx = -g->vx; g->last_hitter = 2;
    }

    if (g->bx <= 0) handle_goal_scored(g, 2);
    else if (g->bx >= ((SCREEN_W - BALL_SZ) << FP_SHIFT)) handle_goal_scored(g, 1);

    update_board_io(g);
    g->update_cycles = timer_read() - t0;
}

/* ---------- Grafis Ringkas ---------- */

static void draw_retro_border(uint8_t outer_col, uint8_t accent_col) {
    fb_frame(2, 2, SCREEN_W - 4, SCREEN_H - 4, outer_col);
    fb_frame(5, 5, SCREEN_W - 10, SCREEN_H - 10, COL_NAVY);
    fb_rect(2, 2, 5, 2, accent_col);
    fb_rect(SCREEN_W - 7, 2, 5, 2, accent_col);
    fb_rect(2, SCREEN_H - 4, 5, 2, accent_col);
    fb_rect(SCREEN_W - 7, SCREEN_H - 4, 5, 2, accent_col);
}

/* Ikon skill 5x5 ringkas (hemat panggilan fb_rect) */
static void draw_skill_icon(int x, int y, int skill_id) {
    uint8_t c = SKILL_INFO[skill_id].col;
    if (skill_id == SKILL_NONE) {
        fb_rect(x + 2, y + 2, 1, 1, COL_DARK_GRAY);
        return;
    }
    fb_rect(x, y, 5, 5, c);
    if (skill_id == SKILL_FIREBALL) {
        fb_rect(x + 1, y + 1, 3, 2, COL_YELLOW);
        fb_rect(x + 2, y + 2, 1, 2, COL_WHITE);
    } else if (skill_id == SKILL_WALL) {
        fb_rect(x, y + 2, 5, 1, COL_BG);
        fb_rect(x + 2, y, 1, 5, COL_BG);
    } else if (skill_id == SKILL_BIG_PAD) {
        fb_rect(x + 1, y + 1, 3, 3, COL_WHITE);
    } else if (skill_id == SKILL_FREEZE) {
        fb_rect(x + 2, y, 1, 5, COL_WHITE);
        fb_rect(x, y + 2, 5, 1, COL_WHITE);
    } else if (skill_id == SKILL_SHRINK) {
        fb_rect(x + 1, y + 1, 3, 3, COL_BG);
    } else { /* ZIGZAG */
        fb_rect(x + 1, y + 1, 3, 1, COL_WHITE);
        fb_rect(x + 1, y + 3, 3, 1, COL_WHITE);
    }
}

static void draw_ball_hd(int x, int y, int ball_skin, uint8_t ori_col,
                         int blink_white, int is_fire, uint32_t tick) {
    if (blink_white) {
        fb_rect(x + 1, y, 2, 4, COL_WHITE);
        fb_rect(x, y + 1, 4, 2, COL_WHITE);
        return;
    }
    if (is_fire) {
        uint8_t c = (tick & 2u) ? COL_RED : COL_YELLOW;
        fb_rect(x + 1, y, 2, 4, c);
        fb_rect(x, y + 1, 4, 2, c);
        fb_rect(x + 1, y + 1, 2, 2, COL_WHITE);
        return;
    }
    if (ball_skin == BSKIN_BASKET) {
        fb_rect(x + 1, y, 2, 4, COL_P2); fb_rect(x, y + 1, 4, 2, COL_P2);
        fb_rect(x + 2, y, 1, 4, COL_BG); fb_rect(x, y + 2, 4, 1, COL_BG);
    } else if (ball_skin == BSKIN_SEPAK) {
        fb_rect(x + 1, y, 2, 4, COL_WHITE); fb_rect(x, y + 1, 4, 2, COL_WHITE);
        fb_rect(x + 1, y + 1, 2, 2, COL_BG);
    } else if (ball_skin == BSKIN_TENIS) {
        fb_rect(x + 1, y, 2, 4, COL_GREEN); fb_rect(x, y + 1, 4, 2, COL_GREEN);
        fb_rect(x, y + 1, 1, 2, COL_WHITE); fb_rect(x + 3, y + 1, 1, 2, COL_WHITE);
    } else if (ball_skin == BSKIN_INDONESIA) {
        fb_rect(x + 1, y, 2, 2, COL_RED); fb_rect(x, y + 1, 4, 1, COL_RED);
        fb_rect(x, y + 2, 4, 1, COL_WHITE); fb_rect(x + 1, y + 3, 2, 1, COL_WHITE);
    } else if (ball_skin == BSKIN_PELANGI) {
        fb_rect(x + 1, y, 2, 1, COL_RED); fb_rect(x, y + 1, 4, 1, COL_YELLOW);
        fb_rect(x, y + 2, 4, 1, COL_GREEN); fb_rect(x + 1, y + 3, 2, 1, COL_P1);
    } else if (ball_skin == BSKIN_EMOT) {
        fb_rect(x + 1, y, 2, 4, COL_YELLOW); fb_rect(x, y + 1, 4, 2, COL_YELLOW);
        fb_rect(x + 1, y + 1, 1, 1, COL_BG); fb_rect(x + 2, y + 1, 1, 1, COL_BG);
        fb_rect(x + 1, y + 3, 2, 1, COL_RED);
    } else {
        fb_rect(x + 1, y, 2, 4, ori_col); fb_rect(x, y + 1, 4, 2, ori_col);
        fb_rect(x + 1, y + 1, 1, 1, COL_WHITE);
    }
}

static void draw_skill_indicator(int x, int y, int last_hitter, uint32_t tick) {
    uint8_t outer = (tick & 8u) ? COL_GOLD : COL_WHITE;
    uint8_t inner = (last_hitter == 1) ? COL_P1 : ((last_hitter == 2) ? COL_MAGENTA : COL_YELLOW);
    fb_frame(x, y, IND_SZ, IND_SZ, outer);
    fb_rect(x + 1, y + 1, IND_SZ - 2, IND_SZ - 2, COL_NAVY);
    fb_rect(x + 3, y + 2, 4, 1, inner);
    fb_rect(x + 6, y + 3, 1, 2, inner);
    fb_rect(x + 4, y + 4, 2, 1, inner);
    fb_rect(x + 4, y + 7, 1, 1, COL_WHITE);
}

/* Bitmap 3x3 per karakter (tiap entri = 3 baris x 3 bit: bit2=kiri, bit1=tengah, bit0=kanan) */
static uint8_t micro3_pattern(char ch) {
    switch (ch) {
        case 'A': return 0x275u; /* 010 / 111 / 101 */
        case 'B': return 0x676u; /* 110 / 111 / 110 */
        case 'C': return 0x747u; /* 111 / 100 / 111 */
        case 'D': return 0x656u; /* 110 / 101 / 110 */
        case 'E': return 0x767u; /* 111 / 110 / 111 */
        case 'F': return 0x764u; /* 111 / 110 / 100 */
        case 'G': return 0x757u; /* 111 / 101 / 111 */
        case 'I': return 0x222u; /* 010 / 010 / 010 */
        case 'K': return 0x565u; /* 101 / 110 / 101 */
        case 'M': return 0x775u; /* 111 / 111 / 101 */
        case 'N': return 0x575u; /* 101 / 111 / 101 */
        case 'R': return 0x675u; /* 110 / 111 / 101 */
        case 'S': return 0x326u; /* 011 / 010 / 110 */
        case 'T': return 0x722u; /* 111 / 010 / 010 */
        case 'U': return 0x557u; /* 101 / 101 / 111 */
        case 'Y': return 0x522u; /* 101 / 010 / 010 */
        case '7': return 0x712u; /* 111 / 001 / 010 */
        case '1': return 0x627u; /* 110 / 010 / 111 */
        case '0': return 0x757u; /* 111 / 101 / 111 */
        default:  return 0u;
    }
}

static void draw_micro_char3(int x, int y, char ch, uint8_t col) {
    uint16_t pat = micro3_pattern(ch);
    int r;
    for (r = 0; r < 3; r++) {
        uint8_t row = (uint8_t)((pat >> ((2 - r) * 3)) & 7u);
        if (row & 4u) fb_rect(x,     y + r, 1, 1, col);
        if (row & 2u) fb_rect(x + 1, y + r, 1, 1, col);
        if (row & 1u) fb_rect(x + 2, y + r, 1, 1, col);
    }
}

static void draw_paddle_symbol3(int x, int y, int sym_id, uint8_t col) {
    if (sym_id == 1) {
        fb_rect(x + 1, y, 1, 7, col);
        fb_rect(x, y + 2, 3, 2, col);
    } else if (sym_id == 2) {
        fb_rect(x, y + 1, 3, 4, col);
        fb_rect(x + 1, y + 5, 1, 2, col);
    } else {
        fb_rect(x + 1, y, 2, 3, col);
        fb_rect(x, y + 3, 3, 2, col);
        fb_rect(x + 1, y + 5, 2, 2, col);
    }
}

static uint8_t get_bot_dark_col(int bot_diff) {
    if (bot_diff == DIFF_EASY) return COL_DARK_GREEN;
    if (bot_diff == DIFF_NORMAL) return COL_RED;
    return COL_PURPLE_DARK;
}

static void draw_amaterasu_paddle(int x, int y, int h, int is_left,
                                  int flash, int frozen, uint32_t tick) {
    int mid_y = y + (h >> 1);
    int fy;
    if (frozen) {
        fb_rect(x, y, PADDLE_W, h, COL_P1);
        fb_frame(x, y, PADDLE_W, h, COL_WHITE);
        return;
    }
    if (flash > 0) {
        fb_rect(x, y, PADDLE_W, h, COL_WHITE);
        return;
    }
    for (fy = y; fy <= y + h - 3; fy += 4) {
        uint8_t fc = ((fy + (int)tick) & 4) ? COL_MAGENTA : COL_RED;
        fb_rect(x - 1, fy, 1, 2, fc);
        fb_rect(x + PADDLE_W, fy + 1, 1, 2, fc);
    }
    fb_rect(x, y, PADDLE_W, h, COL_BG);
    fb_frame(x, y, PADDLE_W, h, (tick & 4u) ? COL_MAGENTA : COL_RED);
    if (h >= 12) {
        fb_rect(x + 1, mid_y - 1, 3, 2, COL_PURPLE_DARK);
        fb_rect(x + (is_left ? 3 : 1), mid_y - 1, 1, 2, COL_WHITE);
    }
}

static void draw_paddle_hd(int x, int y, int h, int is_left, int is_bot,
                           int bot_diff, int motif_idx, int bg_idx, int fg_idx,
                           int flash, int frozen, uint32_t tick) {
    if (is_bot && bot_diff == DIFF_GOD) {
        draw_amaterasu_paddle(x, y, h, is_left, flash, frozen, tick);
        return;
    }

    if (is_bot || motif_idx == 0) {
        uint8_t main_c = is_bot ? BOT_COLS[bot_diff] : SKIN_COLS[bg_idx].col;
        uint8_t dark_c = is_bot ? get_bot_dark_col(bot_diff) : SKIN_COLS[bg_idx].dark_col;
        int mid_y = y + (h >> 1);

        if (frozen) { main_c = COL_P1; dark_c = COL_P1_DARK; }
        if (flash > 0) { fb_rect(x, y, PADDLE_W, h, COL_WHITE); return; }

        fb_rect(x, y, PADDLE_W, h, main_c);
        if (main_c == COL_BG) fb_frame(x, y, PADDLE_W, h, COL_WALL);
        fb_rect(x + (is_left ? 0 : PADDLE_W - 1), y, 1, h, dark_c);
        fb_rect(x, y, PADDLE_W, 2, COL_WALL);
        fb_rect(x, y + h - 2, PADDLE_W, 2, COL_WALL);
        if (h >= 12) fb_rect(x + 1, mid_y, 3, 1, dark_c);
        return;
    }

    uint8_t bg_c   = frozen ? COL_P1    : SKIN_COLS[bg_idx].col;
    uint8_t dark_c = frozen ? COL_P1_DARK : SKIN_COLS[bg_idx].dark_col;
    uint8_t fg_c   = frozen ? COL_WHITE : SKIN_COLS[fg_idx].col;
    int mid_y = y + (h >> 1);

    if (flash > 0) { fb_rect(x, y, PADDLE_W, h, COL_WHITE); return; }

    fb_rect(x, y, PADDLE_W, h, bg_c);
    fb_frame(x, y, PADDLE_W, h, (bg_c == COL_BG) ? COL_WALL : dark_c);

    if (PADDLE_MOTIFS[motif_idx].type == 2) {
        draw_paddle_symbol3(x + 1, mid_y - 3, PADDLE_MOTIFS[motif_idx].sym_id, fg_c);
    } else if (h >= 18) {
        const char *txt = PADDLE_MOTIFS[motif_idx].vert;
        int cy = y + 2, k;
        for (k = 0; k < 4 && txt[k] != '\0'; k++) {
            if (txt[k] != ' ') draw_micro_char3(x + 1, cy, txt[k], fg_c);
            cy += 4;
        }
    } else {
        draw_micro_char3(x + 1, mid_y - 1, PADDLE_MOTIFS[motif_idx].vert[0], fg_c);
    }
}

static void draw_court_markings(void) {
    int y;
    for (y = ARENA_TOP + 2; y <= ARENA_BOT - 6; y += 8) fb_rect(79, y, 2, 4, COL_STEEL);
    fb_frame(70, 52, 20, 20, COL_NAVY);
    fb_rect(79, 61, 2, 2, COL_P1);
}

static void draw_arena_walls(void) {
    fb_rect(0, ARENA_TOP - 2, SCREEN_W, 2, COL_WALL);
    fb_rect(0, ARENA_BOT, SCREEN_W, 2, COL_WALL);
}

static void draw_skill_slots_hud(const game_t *g) {
    int s0_p1 = g->p1_slots[0], s1_p1 = g->p1_slots[1];
    int s0_p2 = g->p2_slots[0], s1_p2 = g->p2_slots[1];

    fb_rect(0, 110, SCREEN_W, 10, COL_BG);

    fb_frame(1, 110, 36, 10, (s0_p1 != SKILL_NONE) ? SKILL_INFO[s0_p1].col : COL_DARK_GRAY);
    fb_text(3, 112, "A", COL_P1);
    draw_skill_icon(10, 112, s0_p1);
    fb_text(17, 112, SKILL_INFO[s0_p1].tag, SKILL_INFO[s0_p1].col);

    fb_frame(38, 110, 36, 10, (s1_p1 != SKILL_NONE) ? SKILL_INFO[s1_p1].col : COL_DARK_GRAY);
    fb_text(40, 112, "D", COL_P1);
    draw_skill_icon(47, 112, s1_p1);
    fb_text(54, 112, SKILL_INFO[s1_p1].tag, SKILL_INFO[s1_p1].col);

    fb_text(75, 112, "SK", COL_GOLD);

    fb_frame(87, 110, 36, 10, (s0_p2 != SKILL_NONE) ? SKILL_INFO[s0_p2].col : COL_DARK_GRAY);
    fb_text(89, 112, "<", COL_MAGENTA);
    draw_skill_icon(96, 112, s0_p2);
    fb_text(103, 112, SKILL_INFO[s0_p2].tag, SKILL_INFO[s0_p2].col);

    fb_frame(124, 110, 36, 10, (s1_p2 != SKILL_NONE) ? SKILL_INFO[s1_p2].col : COL_DARK_GRAY);
    fb_text(126, 112, ">", COL_MAGENTA);
    draw_skill_icon(133, 112, s1_p2);
    fb_text(140, 112, SKILL_INFO[s1_p2].tag, SKILL_INFO[s1_p2].col);
}

static void draw_skill_banner(int x, int y, int who, int skill_id) {
    fb_rect(x, y, 62, 11, COL_BG);
    fb_frame(x, y, 62, 11, (who == 1) ? COL_P1 : COL_MAGENTA);
    draw_skill_icon(x + 2, y + 3, skill_id);
    fb_text(x + 10, y + 2, SKILL_INFO[skill_id].name, SKILL_INFO[skill_id].col);
}

static void draw_hud_scores(const game_t *g) {
    int s1x = (g->score1 >= 10) ? 59 : 65;
    int is_deuce = (g->mode != MODE_ARCADE && g->rule == RULE_KOMPETISI && g->win_target > WIN_SCORE_COMP);
    uint8_t box_col = (g->mode == MODE_ARCADE || is_deuce) ? COL_GOLD : COL_STEEL;

    fb_rect(55, 2, 50, 10, COL_BG);
    fb_frame(54, 1, 52, 12, box_col);
    fb_number(s1x, 3, g->score1, COL_P1);
    fb_text(77, 3, ":", COL_GOLD);
    fb_number(86, 3, g->score2, COL_MAGENTA);

    fb_rect(16, 2, 37, 10, COL_BG);
    fb_rect(107, 2, 33, 10, COL_BG);

    if (g->mode == MODE_ARCADE) {
        fb_text(18, 3, "STG", COL_GOLD);
        fb_number(33, 3, g->arcade_stage + 1, COL_YELLOW);
        fb_text(39, 3, "/4", COL_WALL);
    } else if (is_deuce) {
        fb_text(19, 3, "DEUCE", COL_GOLD);
        fb_text(109, 3, "M:", COL_GOLD);
        fb_number(122, 3, g->win_target, COL_YELLOW);
    } else {
        int i, px = 20;
        int cap = (g->rule == RULE_NORMAL) ? WIN_SCORE_NORM : WIN_SCORE_COMP;
        int step = (g->rule == RULE_NORMAL) ? 4 : 3;
        int w = (g->rule == RULE_NORMAL) ? 3 : 2;
        for (i = 0; i < cap; i++) {
            fb_rect(px, 5, w, 4, (i < g->score1) ? COL_P1 : COL_DARK_GRAY);
            px += step;
        }
        px = 136;
        for (i = 0; i < cap; i++) {
            fb_rect(px, 5, w, 4, (i < g->score2) ? COL_MAGENTA : COL_DARK_GRAY);
            px -= step;
        }
    }
}

static void draw_trophy(int x, int y) {
    fb_rect(x + 2, y, 10, 2, COL_YELLOW);
    fb_rect(x + 2, y + 2, 10, 5, COL_GOLD);
    fb_rect(x + 6, y + 7, 2, 5, COL_YELLOW);
    fb_rect(x + 3, y + 12, 8, 2, COL_WALL);
}

/* ---------- Layar State ---------- */

static void draw_menu_options(const game_t *g) {
    int i, bx;
    fb_rect(8, 32, 144, 75, COL_BG);
    fb_frame(10, 32, 140, 74, COL_STEEL);

    if (g->menu_idx == 0) fb_text(14, 34, ">", COL_YELLOW);
    fb_text(22, 34, "MODE", (g->menu_idx == 0) ? COL_YELLOW : COL_WALL);
    if (g->mode == MODE_ARCADE) fb_text(52, 34, "< ARCADE  >", COL_GOLD);
    else if (g->mode == MODE_1P_CPU) fb_text(52, 34, "< 1P BOT  >", COL_P1);
    else fb_text(52, 34, "< 2P VS   >", COL_MAGENTA);

    if (g->menu_idx == 1) fb_text(14, 41, ">", COL_YELLOW);
    fb_text(22, 41, "SISI", (g->menu_idx == 1) ? COL_YELLOW : COL_WALL);
    if (is_cpu_match(g)) {
        fb_text(52, 41, (g->player_side == SIDE_LEFT) ? "< KIRI    >" : "< KANAN   >",
                (g->player_side == SIDE_LEFT) ? COL_P1 : COL_MAGENTA);
    } else {
        fb_text(52, 41, "P1:L  P2:R", COL_STEEL);
    }

    if (g->menu_idx == 2) fb_text(14, 48, ">", COL_YELLOW);
    fb_text(22, 48, "RULE", (g->menu_idx == 2) ? COL_YELLOW : COL_WALL);
    if (g->mode == MODE_ARCADE) fb_text(52, 48, "4 STAGE (5 PT)", COL_GOLD);
    else if (g->rule == RULE_KOMPETISI) fb_text(52, 48, "< KOMPETISI 11+", COL_GOLD);
    else fb_text(52, 48, "< NORMAL    7PT", COL_GREEN);

    if (g->menu_idx == 3) fb_text(14, 55, ">", COL_YELLOW);
    fb_text(22, 55, "BOT ", (g->menu_idx == 3) ? COL_YELLOW : COL_WALL);
    if (g->mode == MODE_ARCADE) fb_text(52, 55, "EASY KE BOSS GOD", COL_MAGENTA);
    else if (g->mode == MODE_1P_CPU) {
        fb_text(52, 55, "<", COL_WALL);
        fb_text(59, 55, BOT_NAMES[g->bot_diff], BOT_COLS[g->bot_diff]);
        fb_text(98, 55, ">", COL_WALL);
        bx = 112;
        for (i = 0; i < BOT_DIFF_COUNT; i++) {
            fb_rect(bx, 56, 6, 4, (i <= g->bot_diff) ? BOT_COLS[g->bot_diff] : COL_DARK_GRAY);
            bx += 8;
        }
    } else {
        fb_text(59, 55, "2P MODE", COL_STEEL);
    }

    if (g->menu_idx == 4) fb_text(14, 62, ">", COL_YELLOW);
    fb_text(22, 62, "SENS", (g->menu_idx == 4) ? COL_YELLOW : COL_WALL);
    fb_text(52, 62, "<", COL_WALL);
    fb_text(59, 62, SENS_NAMES[g->sens_idx], COL_P1);
    fb_text(98, 62, ">", COL_WALL);
    bx = 112;
    for (i = 0; i < SENS_COUNT; i++) {
        fb_rect(bx, 63, 6, 4, (i <= g->sens_idx) ? COL_GREEN : COL_DARK_GRAY);
        bx += 8;
    }

    if (g->menu_idx == 5) fb_text(14, 69, ">", COL_YELLOW);
    fb_text(22, 69, "BOLA", (g->menu_idx == 5) ? COL_YELLOW : COL_WALL);
    fb_text(52, 69, "<", COL_WALL);
    fb_text(59, 69, BALL_SKINS[g->ball_skin].name, COL_GOLD);
    fb_text(104, 69, ">", COL_WALL);
    draw_ball_hd(124, 70, g->ball_skin, BALL_PAL[g->ball_col_idx].core, 0, 0, 0);

    if (g->menu_idx == 6) { fb_rect(24, 78, 112, 9, COL_NAVY); fb_frame(24, 78, 112, 9, COL_GREEN); }
    draw_text_center(79, ">> MULAI MAIN <<", (g->menu_idx == 6) ? COL_GREEN : COL_WHITE);

    if (g->menu_idx == 7) fb_text(18, 89, ">", COL_P1);
    draw_text_center(89, "GANTI SKIN / KOSTUM", (g->menu_idx == 7) ? COL_P1 : COL_WALL);

    if (g->menu_idx == 8) fb_text(18, 97, ">", COL_GOLD);
    draw_text_center(97, "TIM / KREDIT", (g->menu_idx == 8) ? COL_GOLD : COL_WALL);
}

static void draw_menu_full(const game_t *g) {
    int w = fb_text_width("PONG", 3);
    int tx = (SCREEN_W - w) >> 1;
    fb_clear(COL_BG);
    draw_retro_border(COL_STEEL, COL_P1);
    fb_text_big(tx + 2, 7, "PONG", COL_P1_DARK, 3);
    fb_text_big(tx, 5, "PONG", COL_P1, 3);
    draw_text_center(24, STR_TEAM, COL_GOLD);
    draw_menu_options(g);
    draw_text_center(109, "UP/DN OR W/S: PILIH  LR OR A/D: UBAH", COL_WALL);
}

static void draw_skin_screen(const game_t *g) {
    fb_clear(COL_BG);
    draw_retro_border(COL_P1, COL_GOLD);
    draw_text_center(7, "KOSTUM TONGKAT & BOLA", COL_GOLD);

    fb_frame(104, 18, 48, 76, COL_STEEL);
    fb_text(112, 20, "PREVIEW", COL_WALL);
    draw_paddle_hd(111, 35, PADDLE_H, 1, 0, 0, g->p1_motif, g->p1_bg_col, g->p1_fg_col, 0, 0, 0);
    draw_ball_hd(126, 43, g->ball_skin, BALL_PAL[g->ball_col_idx].core, 0, 0, 0);
    draw_paddle_hd(140, 35, PADDLE_H, 0, 0, 0, g->p2_motif, g->p2_bg_col, g->p2_fg_col, 0, 0, 0);
    fb_text(111, 74, BALL_SKINS[g->ball_skin].name, COL_YELLOW);

    if (g->skin_idx == 0) fb_text(8, 18, ">", COL_YELLOW);
    fb_text(14, 18, "P1 TXT:", COL_WALL);
    fb_text(49, 18, PADDLE_MOTIFS[g->p1_motif].label, COL_P1);

    if (g->skin_idx == 1) fb_text(8, 27, ">", COL_YELLOW);
    fb_text(14, 27, "P1 BG :", COL_WALL);
    fb_text(49, 27, SKIN_COLS[g->p1_bg_col].name, COL_WALL);

    if (g->skin_idx == 2) fb_text(8, 36, ">", COL_YELLOW);
    fb_text(14, 36, "P1 HRF:", COL_WALL);
    fb_text(49, 36, SKIN_COLS[g->p1_fg_col].name, COL_WALL);

    if (g->skin_idx == 3) fb_text(8, 46, ">", COL_YELLOW);
    fb_text(14, 46, "P2 TXT:", COL_WALL);
    fb_text(49, 46, PADDLE_MOTIFS[g->p2_motif].label, COL_MAGENTA);

    if (g->skin_idx == 4) fb_text(8, 55, ">", COL_YELLOW);
    fb_text(14, 55, "P2 BG :", COL_WALL);
    fb_text(49, 55, SKIN_COLS[g->p2_bg_col].name, COL_WALL);

    if (g->skin_idx == 5) fb_text(8, 64, ">", COL_YELLOW);
    fb_text(14, 64, "P2 HRF:", COL_WALL);
    fb_text(49, 64, SKIN_COLS[g->p2_fg_col].name, COL_WALL);

    if (g->skin_idx == 6) fb_text(8, 74, ">", COL_YELLOW);
    fb_text(14, 74, "BOLA  :", COL_WALL);
    fb_text(49, 74, BALL_SKINS[g->ball_skin].name, COL_GOLD);

    if (g->skin_idx == 7) fb_text(8, 83, ">", COL_YELLOW);
    fb_text(14, 83, "WRN OR:", COL_WALL);
    fb_text(49, 83, (g->ball_skin == BSKIN_ORI) ? BALL_PAL[g->ball_col_idx].name : "CUSTOM ", COL_YELLOW);

    if (g->skin_idx == 8) { fb_rect(26, 95, 108, 10, COL_NAVY); fb_frame(26, 95, 108, 10, COL_GREEN); }
    draw_text_center(97, "SIMPAN & KEMBALI", (g->skin_idx == 8) ? COL_GREEN : COL_WHITE);
    draw_text_center(109, "KIRI/KANAN: GANTI", COL_WALL);
}

static void draw_credits_screen(void) {
    fb_clear(COL_BG);
    draw_retro_border(COL_GOLD, COL_P1);
    draw_text_center(8, "TIM PENGEMBANG", COL_P1);
    draw_text_center(16, STR_TEAM, COL_GOLD);
    fb_rect(12, 24, 136, 1, COL_STEEL);

    fb_text(10, 29, "25090620019 ADITIYA FAREL M.", COL_WHITE);
    fb_text(10, 40, "25090620021 FARAH NAURA L.", COL_P1);
    fb_text(10, 51, "25090620023 DENTA HERO PRADANA", COL_YELLOW);
    fb_text(10, 62, "25090620027 DANANG LUTVIYANTO", COL_GREEN);
    fb_text(10, 73, "25090620029 AKBAR ANGZILILMINAN", COL_MAGENTA);

    draw_text_center(90, "TEKNIK ELEKTRONIKA - FV UNY", COL_WALL);
    draw_text_center(103, "ENTER / SPACE: KEMBALI", COL_GREEN);
}

static void draw_stage_clear_screen(const game_t *g) {
    int s1x = (g->score1 >= 10) ? 61 : 67;
    fb_clear(COL_BG);
    draw_retro_border(COL_GREEN, COL_GOLD);
    draw_trophy(73, 10);
    draw_text_big_center(27, "STAGE CLEAR", COL_GREEN, 2);

    fb_text(38, 46, "STAGE", COL_WALL);
    fb_number(62, 46, g->arcade_stage + 1, COL_YELLOW);
    fb_text(72, 46, "SELESAI!", COL_GOLD);

    fb_frame(44, 57, 72, 16, COL_STEEL);
    fb_number(s1x, 62, g->score1, COL_P1);
    fb_text(77, 62, "-", COL_WHITE);
    fb_number(86, 62, g->score2, COL_MAGENTA);

    fb_text(22, 78, "LANJUT:", COL_WALL);
    fb_text(62, 78, BOT_NAMES[g->arcade_stage + 1], BOT_COLS[g->arcade_stage + 1]);

    draw_text_center(93, "ENTER: LANJUT STAGE", COL_GREEN);
    draw_text_center(103, "SPACE: KE MENU", COL_WHITE);
}

static void draw_play_full(const game_t *g, render_t *r) {
    int is_bot = is_cpu_match(g);
    int left_is_bot  = (is_bot && g->player_side == SIDE_RIGHT);
    int right_is_bot = (is_bot && g->player_side == SIDE_LEFT);
    int p1_h = get_p1_height(g);
    int p2_h = get_p2_height(g);
    fb_clear(COL_BG);

    fb_text(2, 3, left_is_bot ? BOT_SHORT[g->bot_diff] : "P1",
            left_is_bot ? BOT_COLS[g->bot_diff] : COL_P1);
    fb_text(right_is_bot ? 141 : 145, 3, right_is_bot ? BOT_SHORT[g->bot_diff] : (is_bot ? "P1" : "P2"),
            right_is_bot ? BOT_COLS[g->bot_diff] : COL_MAGENTA);

    draw_hud_scores(g);
    draw_arena_walls();
    draw_court_markings();
    draw_skill_slots_hud(g);

    r->p1_y = g->p1_y; r->p2_y = g->p2_y; r->p1_h = p1_h; r->p2_h = p2_h;
    r->p1_wall_on = (g->p1_wall_timer > 0); r->p2_wall_on = (g->p2_wall_timer > 0);
    r->ind_visible = g->ind_active; r->ind_x = g->ind_x; r->ind_y = g->ind_y;
    r->banner_visible = 0;
    r->bx = g->bx >> FP_SHIFT; r->by = g->by >> FP_SHIFT;
    r->last_s1 = g->score1; r->last_s2 = g->score2; r->last_target = g->win_target;
    r->last_p1_s0 = g->p1_slots[0]; r->last_p1_s1 = g->p1_slots[1];
    r->last_p2_s0 = g->p2_slots[0]; r->last_p2_s1 = g->p2_slots[1];
    r->ball_visible = 1; r->trail_count = 0;

    if (r->p1_wall_on) fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_GOLD);
    if (r->p2_wall_on) fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_GOLD);
    if (g->ind_active) draw_skill_indicator(g->ind_x, g->ind_y, g->last_hitter, g->tick);

    draw_paddle_hd(P1_X, r->p1_y, p1_h, 1, left_is_bot, g->bot_diff,
                   g->p1_motif, g->p1_bg_col, g->p1_fg_col, g->p1_flash, g->p1_freeze_timer > 0, g->tick);
    draw_paddle_hd(P2_X, r->p2_y, p2_h, 0, right_is_bot, g->bot_diff,
                   g->p2_motif, g->p2_bg_col, g->p2_fg_col, g->p2_flash, g->p2_freeze_timer > 0, g->tick);
    draw_ball_hd(r->bx, r->by, g->ball_skin, BALL_PAL[g->ball_col_idx].core, 0, g->fire_active, g->tick);
}

static void draw_pause_options(const game_t *g) {
    fb_rect(22, 31, 116, 63, COL_BG);

    if (g->pause_idx == 0) fb_text(25, 33, ">", COL_GREEN);
    fb_text(33, 33, "LANJUT MAIN", (g->pause_idx == 0) ? COL_GREEN : COL_WHITE);

    if (g->pause_idx == 1) fb_text(25, 43, ">", COL_YELLOW);
    fb_text(33, 43, "BOT :", COL_WALL);
    if (g->mode == MODE_2P_VS) fb_text(74, 43, "2P MODE", COL_STEEL);
    else fb_text(74, 43, BOT_NAMES[g->bot_diff], BOT_COLS[g->bot_diff]);

    if (g->pause_idx == 2) fb_text(25, 53, ">", COL_YELLOW);
    fb_text(33, 53, "SENS:", COL_WALL);
    fb_text(74, 53, SENS_NAMES[g->sens_idx], COL_P1);

    if (g->pause_idx == 3) fb_text(25, 63, ">", COL_YELLOW);
    fb_text(33, 63, "BOLA:", COL_WALL);
    fb_text(74, 63, BALL_SKINS[g->ball_skin].name, COL_GOLD);

    if (g->pause_idx == 4) fb_text(25, 73, ">", COL_P1);
    fb_text(33, 73, "ULANG RONDE", (g->pause_idx == 4) ? COL_P1 : COL_WALL);

    if (g->pause_idx == 5) fb_text(25, 83, ">", COL_RED);
    fb_text(33, 83, "KE MENU UTAMA", (g->pause_idx == 5) ? COL_RED : COL_WALL);
}

static void draw_pause_full(const game_t *g) {
    fb_rect(18, 12, 124, 96, COL_BG);
    fb_frame(18, 12, 124, 96, COL_GOLD);
    draw_text_big_center(16, "PAUSE", COL_GOLD, 2);
    draw_pause_options(g);
    draw_text_center(97, STR_TEAM, COL_GOLD);
}

static void draw_gameover_full(const game_t *g) {
    int s1x = (g->score1 >= 10) ? 61 : 67;
    int human_won = is_cpu_match(g) &&
                    ((g->player_side == SIDE_LEFT && g->winner == 1) ||
                     (g->player_side == SIDE_RIGHT && g->winner == 2));

    fb_clear(COL_BG);
    draw_retro_border((g->mode == MODE_ARCADE && human_won) ? COL_GOLD : COL_RED, COL_GOLD);
    draw_trophy(73, 8);

    if (g->mode == MODE_ARCADE && human_won) {
        draw_text_big_center(24, "JUARA!", COL_GOLD, 2);
        draw_text_center(42, "BOSS GOD KALAH!", COL_GREEN);
    } else {
        draw_text_big_center(24, "GAME OVER", COL_RED, 2);
        if (is_cpu_match(g)) {
            if (human_won) draw_text_center(42, "PEMAIN MENANG!", COL_P1);
            else draw_text_center(42, (g->bot_diff == DIFF_GOD) ? "BOSS GOD MENANG!" : "BOT MENANG!", COL_MAGENTA);
        } else {
            draw_text_center(42, (g->winner == 1) ? "PEMAIN 1 MENANG!" : "PEMAIN 2 MENANG!",
                             (g->winner == 1) ? COL_P1 : COL_MAGENTA);
        }
    }

    fb_frame(36, 52, 88, 22, COL_STEEL);
    draw_text_center(55, (g->mode == MODE_ARCADE) ? "ARCADE" : ((g->rule == RULE_KOMPETISI) ? "KOMPETISI" : "NORMAL"), COL_GOLD);
    fb_number(s1x, 64, g->score1, COL_P1);
    fb_text(77, 64, "-", COL_WHITE);
    fb_number(86, 64, g->score2, COL_MAGENTA);

    draw_text_center(78, STR_TEAM, COL_GOLD);
    draw_text_center(89, "ENTER: MAIN LAGI", COL_GREEN);
    draw_text_center(100, "SPACE: KE MENU", COL_WHITE);
}

static void game_draw(const game_t *g) {
    static render_t r = {0};

    if (r.last_state != g->state) {
        if (g->state == ST_MENU) {
            draw_menu_full(g);
            r.last_mode = g->mode; r.last_side = g->player_side; r.last_rule = g->rule;
            r.last_bot_diff = g->bot_diff; r.last_sens = g->sens_idx;
            r.last_ball_skin = g->ball_skin; r.last_ball_col = g->ball_col_idx; r.last_menu_idx = g->menu_idx;
        } else if (g->state == ST_SKIN) {
            draw_skin_screen(g);
            r.last_skin_idx = g->skin_idx; r.last_p1_motif = g->p1_motif; r.last_p1_bg = g->p1_bg_col;
            r.last_p1_fg = g->p1_fg_col; r.last_p2_motif = g->p2_motif; r.last_p2_bg = g->p2_bg_col;
            r.last_p2_fg = g->p2_fg_col; r.last_ball_skin = g->ball_skin; r.last_ball_col = g->ball_col_idx;
        } else if (g->state == ST_CREDITS) draw_credits_screen();
        else if (g->state == ST_STAGE_CLEAR) draw_stage_clear_screen(g);
        else if (g->state == ST_PLAY) draw_play_full(g, &r);
        else if (g->state == ST_PAUSE) {
            draw_pause_full(g);
            r.last_bot_diff = g->bot_diff; r.last_sens = g->sens_idx;
            r.last_ball_skin = g->ball_skin; r.last_pause_idx = g->pause_idx;
        } else if (g->state == ST_GAMEOVER) draw_gameover_full(g);
        r.last_state = g->state;
        return;
    }

    if (g->state == ST_MENU) {
        if (r.last_mode != g->mode || r.last_side != g->player_side || r.last_rule != g->rule ||
            r.last_bot_diff != g->bot_diff || r.last_sens != g->sens_idx ||
            r.last_ball_skin != g->ball_skin || r.last_menu_idx != g->menu_idx) {
            draw_menu_options(g);
            r.last_mode = g->mode; r.last_side = g->player_side; r.last_rule = g->rule;
            r.last_bot_diff = g->bot_diff; r.last_sens = g->sens_idx;
            r.last_ball_skin = g->ball_skin; r.last_menu_idx = g->menu_idx;
        }
        return;
    }

    if (g->state == ST_SKIN) {
        if (r.last_skin_idx != g->skin_idx || r.last_p1_motif != g->p1_motif || r.last_p1_bg != g->p1_bg_col ||
            r.last_p1_fg != g->p1_fg_col || r.last_p2_motif != g->p2_motif || r.last_p2_bg != g->p2_bg_col ||
            r.last_p2_fg != g->p2_fg_col || r.last_ball_skin != g->ball_skin || r.last_ball_col != g->ball_col_idx) {
            draw_skin_screen(g);
            r.last_skin_idx = g->skin_idx; r.last_p1_motif = g->p1_motif; r.last_p1_bg = g->p1_bg_col;
            r.last_p1_fg = g->p1_fg_col; r.last_p2_motif = g->p2_motif; r.last_p2_bg = g->p2_bg_col;
            r.last_p2_fg = g->p2_fg_col; r.last_ball_skin = g->ball_skin; r.last_ball_col = g->ball_col_idx;
        }
        return;
    }

    if (g->state == ST_PAUSE) {
        if (r.last_bot_diff != g->bot_diff || r.last_sens != g->sens_idx ||
            r.last_ball_skin != g->ball_skin || r.last_pause_idx != g->pause_idx) {
            draw_pause_options(g);
            r.last_bot_diff = g->bot_diff; r.last_sens = g->sens_idx;
            r.last_ball_skin = g->ball_skin; r.last_pause_idx = g->pause_idx;
        }
        return;
    }

    if (g->state == ST_PLAY) {
        int i;
        int is_bot = is_cpu_match(g);
        int left_is_bot  = (is_bot && g->player_side == SIDE_RIGHT);
        int right_is_bot = (is_bot && g->player_side == SIDE_LEFT);
        int left_is_boss  = (left_is_bot && g->bot_diff == DIFF_GOD);
        int right_is_boss = (right_is_bot && g->bot_diff == DIFF_GOD);
        int cur_bx = g->bx >> FP_SHIFT, cur_by = g->by >> FP_SHIFT;
        int cur_p1_h = get_p1_height(g), cur_p2_h = get_p2_height(g);
        int p1_wall = (g->p1_wall_timer > 0), p2_wall = (g->p2_wall_timer > 0);
        const ball_pal_t *bp = &BALL_PAL[g->ball_col_idx];

        for (i = 0; i < r.trail_count; i++) fb_rect(r.trail_x[i], r.trail_y[i], BALL_SZ, BALL_SZ, COL_BG);
        if (r.ball_visible) fb_rect(r.bx, r.by, BALL_SZ, BALL_SZ, COL_BG);
        if (r.ind_visible) { fb_rect(r.ind_x, r.ind_y, IND_SZ, IND_SZ, COL_BG); r.ind_visible = 0; }
        if (r.banner_visible) { fb_rect(r.banner_x, r.banner_y, 62, 11, COL_BG); r.banner_visible = 0; }

        if (left_is_boss) fb_rect(P1_X - 1, r.p1_y, PADDLE_W + 2, r.p1_h, COL_BG);
        else if (r.p1_y != g->p1_y || r.p1_h != cur_p1_h) fb_rect(P1_X, r.p1_y, PADDLE_W, r.p1_h, COL_BG);
        r.p1_y = g->p1_y; r.p1_h = cur_p1_h;

        if (right_is_boss) fb_rect(P2_X - 1, r.p2_y, PADDLE_W + 2, r.p2_h, COL_BG);
        else if (r.p2_y != g->p2_y || r.p2_h != cur_p2_h) fb_rect(P2_X, r.p2_y, PADDLE_W, r.p2_h, COL_BG);
        r.p2_y = g->p2_y; r.p2_h = cur_p2_h;

        if (p1_wall) { fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, (g->tick & 4u) ? COL_GOLD : COL_YELLOW); r.p1_wall_on = 1; }
        else if (r.p1_wall_on) { fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_BG); r.p1_wall_on = 0; }

        if (p2_wall) { fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, (g->tick & 4u) ? COL_GOLD : COL_YELLOW); r.p2_wall_on = 1; }
        else if (r.p2_wall_on) { fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_BG); r.p2_wall_on = 0; }

        draw_arena_walls();
        draw_court_markings();

        if (g->ind_active) {
            draw_skill_indicator(g->ind_x, g->ind_y, g->last_hitter, g->tick);
            r.ind_x = g->ind_x; r.ind_y = g->ind_y; r.ind_visible = 1;
        }

        if (g->skill_banner_timer > 0 && g->skill_banner_id != SKILL_NONE) {
            int bx_ban = (g->skill_banner_who == 1) ? 14 : 84;
            draw_skill_banner(bx_ban, 18, g->skill_banner_who, g->skill_banner_id);
            r.banner_x = bx_ban; r.banner_y = 18; r.banner_visible = 1;
        }

        draw_paddle_hd(P1_X, g->p1_y, cur_p1_h, 1, left_is_bot, g->bot_diff,
                       g->p1_motif, g->p1_bg_col, g->p1_fg_col, g->p1_flash, g->p1_freeze_timer > 0, g->tick);
        draw_paddle_hd(P2_X, g->p2_y, cur_p2_h, 0, right_is_bot, g->bot_diff,
                       g->p2_motif, g->p2_bg_col, g->p2_fg_col, g->p2_flash, g->p2_freeze_timer > 0, g->tick);

        r.trail_count = 0;
        if (g->serve_timer == 0 && g->trail_len > 0) {
            for (i = g->trail_len - 1; i >= 0; i--) {
                int tx = g->trail_x[i], ty = g->trail_y[i];
                uint8_t tc = (i == 0) ? (g->fire_active ? COL_GOLD : bp->mid) : (g->fire_active ? COL_RED : bp->dim);
                fb_rect(tx + 1, ty + 1, 3 - i, 3 - i, tc);
                r.trail_x[i] = tx; r.trail_y[i] = ty;
            }
            r.trail_count = g->trail_len;
        }

        draw_ball_hd(cur_bx, cur_by, g->ball_skin, bp->core,
                     (g->serve_timer > 0 && (g->serve_timer & 8)), g->fire_active, g->tick);
        r.bx = cur_bx; r.by = cur_by; r.ball_visible = 1;

        if (r.last_s1 != g->score1 || r.last_s2 != g->score2 || r.last_target != g->win_target) {
            draw_hud_scores(g);
            r.last_s1 = g->score1; r.last_s2 = g->score2; r.last_target = g->win_target;
        }

        if (r.last_p1_s0 != g->p1_slots[0] || r.last_p1_s1 != g->p1_slots[1] ||
            r.last_p2_s0 != g->p2_slots[0] || r.last_p2_s1 != g->p2_slots[1]) {
            draw_skill_slots_hud(g);
            r.last_p1_s0 = g->p1_slots[0]; r.last_p1_s1 = g->p1_slots[1];
            r.last_p2_s0 = g->p2_slots[0]; r.last_p2_s1 = g->p2_slots[1];
        }
    }
}

int main(void) {
    game_t g;
    hal_init();
    game_init(&g);

    for (;;) {
        wait_vsync();
        game_input(&g);
        game_update(&g);
        game_draw(&g);
    }
}