/*
- PONG PIXEL RETRO-HD - KELOMPOK 04
- Game 2D pada Prosesor RISC-V (RV32I) di FPGA Basys 3
- Fitur Wajib : 2P (W/S & UP/DOWN bersamaan), 60 FPS, Skor VGA + 7-Seg, Replay
- Aturan Main : Mode KOMPETISI (Menang 11 Poin + Deuce) & Mode NORMAL (Menang 7 Poin)
- Fitur Bonus : Mode 1P vs BOT dengan 4 Tingkat Kesulitan (EASY, NORMAL, HARD, GOD),
-               Sistem 6 Skill + Indikator (?) Tengah Arena + 2 Slot Skill Berikon,
-               Visual Retro-HD (Raket 3D, Bola Membulat + Trail, Ornamen Arcade),
-               Menu Pause Lengkap (Lanjut, Level Bot, Sensitivitas, Warna Bola, Ulang, Menu)
 */

#include <stdint.h>
#include "hal.h"
#include "keys.h"

/* Fallback definisi tombol A & D jika belum didefinisikan di keys.h */
#ifndef KEY_A
#define KEY_A 'A'
#endif
#ifndef KEY_D
#define KEY_D 'D'
#endif

/* Ubah menjadi 1 hanya jika modul timer32.vhd (Langkah 7) sudah dipasang di soc.vhd */
#define ENABLE_HW_TIMER 0

/* Dimensi layar & arena (Framebuffer 160x120, upscale 4x -> VGA 640x480) */
#define SCREEN_W   160
#define SCREEN_H   120
#define ARENA_TOP  16
#define ARENA_BOT  108 /* Disisakan 12 px di bawah untuk bilah 2 Slot Skill */

/* Dimensi objek */
#define PADDLE_W      5
#define PADDLE_H      20
#define PADDLE_H_BIG  36
#define PADDLE_H_TINY 10
#define P1_X          6
#define P2_X          (SCREEN_W - 6 - PADDLE_W) /* 149 */
#define BALL_SZ       4
#define TRAIL_LEN     3
#define IND_SZ        10

/* Parameter fisika fixed-point (skala x16 = geser 4 bit) */
#define FP_SHIFT   4
#define BASE_VX    22   /* 1.375 px/frame */
#define VX_STEP    3    /* +0.1875 px/frame per pantulan */
#define MAX_VX     52   /* 3.25 px/frame (< PADDLE_W, anti-tunneling) */
#define FIRE_VX    68   /* 4.25 px/frame untuk Bola Berapi */
#define MAX_VY     36   /* 2.25 px/frame */

/* Aturan permainan & jumlah pilihan pengaturan */
#define WIN_SCORE_COMP 11 /* Mode Kompetisi: 11 poin + Deuce */
#define WIN_SCORE_NORM 7  /* Mode Normal: 7 poin langsung menang */
#define MAX_SCORE_CAP  99 /* Batas aman tampilan 2 digit */
#define SERVE_DELAY    45 /* 0.75 detik pada 60 FPS */
#define BOT_DIFF_COUNT 4
#define SENS_COUNT     4
#define BALL_COL_COUNT 6
#define MENU_OPT_CNT   6
#define PAUSE_OPT_CNT  6
#define SKILL_COUNT    6
#define SKILL_SLOTS    2

/* Palet Warna Retro Arcade RGB332 (rrrgggbb) */
#define COL_BG        0x00 /* Hitam pekat */
#define COL_NAVY      0x02 /* Biru tua arcade */
#define COL_DARK_GRAY 0x24 /* Abu sangat gelap */
#define COL_NET       0x49 /* Abu gelap */
#define COL_WALL      0xB6 /* Perak / abu terang */
#define COL_WHITE     0xFF /* Putih */
#define COL_P1        0x1F /* Cyan neon */
#define COL_P1_DARK   0x0A /* Cyan gelap (shading) */
#define COL_P2        0xF0 /* Oranye neon */
#define COL_P2_DARK   0x84 /* Oranye gelap (shading) */
#define COL_GOLD      0xF4 /* Emas retro */
#define COL_YELLOW    0xFC /* Kuning */
#define COL_RED       0xE0 /* Merah */
#define COL_GREEN     0x1C /* Hijau neon */
#define COL_MAGENTA   0xE3 /* Magenta neon */

typedef enum {
    ST_NONE = 0,
    ST_MENU,
    ST_PLAY,
    ST_PAUSE,
    ST_GAMEOVER
} state_t;

typedef enum {
    MODE_1P_CPU = 0,
    MODE_2P_VS  = 1
} mode_t;

typedef enum {
    RULE_KOMPETISI = 0, /* 11 poin + Deuce (selisih minimal 2 poin) */
    RULE_NORMAL    = 1  /* 7 poin langsung menang */
} rule_t;

typedef enum {
    DIFF_EASY   = 0,
    DIFF_NORMAL = 1,
    DIFF_HARD   = 2,
    DIFF_GOD    = 3
} bot_diff_t;

typedef enum {
    SKILL_NONE     = 0,
    SKILL_FIREBALL = 1, /* Bola berapi: super cepat + bernilai 2 poin */
    SKILL_WALL     = 2, /* Gawang terblok penuh selama 5 detik */
    SKILL_BIG_PAD  = 3, /* Perbesar raket sendiri selama 6 detik */
    SKILL_FREEZE   = 4, /* Bekukan raket lawan selama 2.5 detik */
    SKILL_SHRINK   = 5, /* Kecilkan raket lawan selama 6 detik */
    SKILL_ZIGZAG   = 6  /* Bola bergerak zig-zag selama 4 detik */
} skill_id_t;

/* Tabel metadata skill (ukuran struct 16 byte = pangkat 2, nol __mulsi3) */
typedef struct {
    const char *name;
    const char *tag;
    uint8_t col;
    uint8_t col_dark;
    uint8_t pad[6];
} skill_info_t;

static const skill_info_t SKILL_INFO[SKILL_COUNT + 1] = {
    { "KOSONG", "---", COL_DARK_GRAY, COL_BG,      {0} },
    { "API",    "FIR", COL_RED,       COL_GOLD,    {0} },
    { "GAWANG", "WAL", COL_GOLD,      COL_YELLOW,  {0} },
    { "BESAR",  "BIG", COL_GREEN,     COL_P1_DARK, {0} },
    { "BEKU",   "FRZ", COL_P1,        COL_WHITE,   {0} },
    { "KECIL",  "SHR", COL_MAGENTA,   COL_P2_DARK, {0} },
    { "ZIGZAG", "ZIG", COL_YELLOW,    COL_P2,      {0} }
};

/* Tabel tingkat kesulitan BOT (4 elemen -> indexing pakai shift, nol __mulsi3) */
static const char * const BOT_NAMES[BOT_DIFF_COUNT] = {
    "EASY  ", "NORMAL", "HARD  ", "GOD   "
};
static const char * const BOT_SHORT[BOT_DIFF_COUNT] = {
    "ESY", "NRM", "HRD", "GOD"
};
static const uint8_t BOT_COLS[BOT_DIFF_COUNT] = {
    COL_GREEN, COL_P2, COL_MAGENTA, COL_RED
};

/* Tabel profil warna bola + gradasi jejak (ukuran struct 8 byte = pangkat 2) */
typedef struct {
    const char *name;
    uint8_t core;
    uint8_t mid;
    uint8_t dim;
    uint8_t pad;
} ball_pal_t;

static const ball_pal_t BALL_PAL[BALL_COL_COUNT] = {
    { "KUNING", 0xFC, 0xB4, 0x68, 0 },
    { "HIJAU",  0x1C, 0x14, 0x08, 0 },
    { "MERAH",  0xE0, 0xA0, 0x60, 0 },
    { "CYAN",   0x1F, 0x16, 0x09, 0 },
    { "UNGU",   0xE3, 0xA2, 0x61, 0 },
    { "PUTIH",  0xFF, 0x92, 0x49, 0 }
};

/* Tabel sensitivitas raket pemain (kecepatan fixed-point x16 per frame) */
static const int SENS_SPEEDS[SENS_COUNT] = { 20, 32, 44, 56 };
static const char * const SENS_NAMES[SENS_COUNT] = {
    "LAMBAT", "NORMAL", "CEPAT ", "TURBO "
};

typedef struct {
    state_t  state;
    mode_t   mode;
    rule_t   rule;          /* 0=KOMPETISI (11+Deuce), 1=NORMAL (7 poin) */
    int      bot_diff;      /* 0=EASY, 1=NORMAL, 2=HARD, 3=GOD */
    int      sens_idx;      /* 0..3: Lambat, Normal, Cepat, Turbo */
    int      ball_col_idx;  /* 0..5: indeks palet BALL_PAL */
    int      menu_idx;      /* 0=Mode, 1=Rule, 2=Bot, 3=Sens, 4=Bola, 5=Mulai */
    int      pause_idx;     /* 0=Lanjut, 1=Bot, 2=Sens, 3=Bola, 4=Ulang, 5=Menu */

    int      score1;
    int      score2;
    int      win_target;    /* Target menang aktif (7 di Normal; 11+ di Kompetisi) */
    int      winner;        /* 1 = P1, 2 = P2/BOT */

    /* Posisi raket (fixed-point x16 untuk gerakan halus + koordinat piksel) */
    int      p1_yf;
    int      p2_yf;
    int      p1_y;
    int      p2_y;
    int      p1_flash;      /* Efek kilat benturan raket kiri */
    int      p2_flash;      /* Efek kilat benturan raket kanan */

    /* Posisi & kecepatan bola (fixed-point x16) */
    int      bx;
    int      by;
    int      vx;
    int      vy;

    /* Riwayat jejak bola (motion trail) dalam koordinat piksel */
    int      trail_x[TRAIL_LEN];
    int      trail_y[TRAIL_LEN];
    int      trail_len;

    /* Sistem Skill & Indikator Arena */
    int      last_hitter;       /* 0 = belum ada, 1 = P1, 2 = P2/BOT */
    int      p1_slots[SKILL_SLOTS];
    int      p2_slots[SKILL_SLOTS];
    int      ind_active;        /* 1 = indikator tampil di arena */
    int      ind_x;
    int      ind_y;
    int      ind_timer;         /* Hitung mundur kemunculan indikator */

    /* Status Efek Skill Aktif */
    int      fire_active;       /* 1 = bola berapi aktif (super cepat + 2 poin) */
    int      zigzag_timer;      /* Durasi bola zig-zag */
    int      p1_wall_timer;     /* Durasi blok penuh gawang P1 */
    int      p2_wall_timer;     /* Durasi blok penuh gawang P2 */
    int      p1_freeze_timer;   /* Durasi raket P1 membeku */
    int      p2_freeze_timer;   /* Durasi raket P2 membeku */
    int      p1_size_mod;       /* 0 = normal, +1 = besar, -1 = kecil */
    int      p1_size_timer;
    int      p2_size_mod;       /* 0 = normal, +1 = besar, -1 = kecil */
    int      p2_size_timer;
    int      skill_banner_timer;/* Pop-up notifikasi skill baru didapat */
    int      skill_banner_who;  /* 1 = P1, 2 = P2 */
    int      skill_banner_id;

    /* Status alur & input */
    int      serve_timer;
    int      score_flash;
    int      rally;
    uint32_t tick;
    uint32_t update_cycles;

    /* Input tersimpan dari game_input() */
    int      in_p1_up;
    int      in_p1_dn;
    int      in_p2_up;
    int      in_p2_dn;
} game_t;

/* Cache rendering agar game_draw(const game_t *g) tetap bebas flicker */
typedef struct {
    state_t last_state;
    mode_t  last_mode;
    rule_t  last_rule;
    int     last_bot_diff;
    int     last_sens;
    int     last_ball_col;
    int     last_menu_idx;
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

/* ---------- Utilitas Dasar (Tanpa pustaka standar C & tanpa kali/bagi) ---------- */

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
    uint16_t r = rand16() & 7u; /* 0..7 */
    if (r >= SKILL_COUNT) {
        r -= SKILL_COUNT;       /* 0..5 tanpa modulo (%) */
    }
    return (int)r + 1;          /* 1..6 */
}

static void spawn_skill_indicator(game_t *g) {
    /* Area tengah arena: X dalam [44..107], Y dalam [28..89] */
    g->ind_x = 44 + (int)(rand16() & 63u);
    g->ind_y = 28 + (int)(rand16() & 61u);
    g->ind_active = 1;
}

static void store_player_skill(game_t *g, int player, int skill_id) {
    int *slots = (player == 1) ? g->p1_slots : g->p2_slots;
    if (slots[0] == SKILL_NONE) {
        slots[0] = skill_id;
    } else if (slots[1] == SKILL_NONE) {
        slots[1] = skill_id;
    } else {
        /* Jika 2 slot penuh, geser slot lama dan simpan skill terbaru di slot 2 */
        slots[0] = slots[1];
        slots[1] = skill_id;
    }
    g->skill_banner_who = player;
    g->skill_banner_id = skill_id;
    g->skill_banner_timer = 75; /* Tampil 1.25 detik */
}

static void activate_player_skill(game_t *g, int player, int slot_idx) {
    int *slots = (player == 1) ? g->p1_slots : g->p2_slots;
    int sk = slots[slot_idx];
    if (sk == SKILL_NONE) {
        return;
    }
    slots[slot_idx] = SKILL_NONE;

    if (sk == SKILL_FIREBALL) {
        g->fire_active = 1;
        /* Arahkan bola berapi melesat cepat ke arah lawan jika sedang menuju ke sana */
        if (player == 1 && g->vx > 0 && g->vx < FIRE_VX) {
            g->vx = FIRE_VX;
        } else if (player == 2 && g->vx < 0 && g->vx > -FIRE_VX) {
            g->vx = -FIRE_VX;
        }
    } else if (sk == SKILL_WALL) {
        if (player == 1) {
            g->p1_wall_timer = 300; /* 5 detik blok penuh gawang P1 */
        } else {
            g->p2_wall_timer = 300; /* 5 detik blok penuh gawang P2 */
        }
    } else if (sk == SKILL_BIG_PAD) {
        if (player == 1) {
            g->p1_size_mod = 1;
            g->p1_size_timer = 360; /* 6 detik raket besar */
        } else {
            g->p2_size_mod = 1;
            g->p2_size_timer = 360;
        }
    } else if (sk == SKILL_FREEZE) {
        if (player == 1) {
            g->p2_freeze_timer = 150; /* 2.5 detik lawan membeku */
        } else {
            g->p1_freeze_timer = 150;
        }
    } else if (sk == SKILL_SHRINK) {
        if (player == 1) {
            g->p2_size_mod = -1;
            g->p2_size_timer = 360; /* 6 detik lawan mengecil */
        } else {
            g->p1_size_mod = -1;
            g->p1_size_timer = 360;
        }
    } else if (sk == SKILL_ZIGZAG) {
        g->zigzag_timer = 240; /* 4 detik lintasan zig-zag */
        if (g->vy > -18 && g->vy < 18) {
            g->vy = (g->vy >= 0) ? 22 : -22;
        }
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
    int w = fb_text_width(s, 1);
    fb_text((SCREEN_W - w) >> 1, y, s, col);
}

static void draw_text_big_center(int y, const char *s, uint8_t col, int scale) {
    int w = fb_text_width(s, scale);
    fb_text_big((SCREEN_W - w) >> 1, y, s, col, scale);
}

/* ---------- Pengaturan Ronde & Tampilan Periferal Basys 3 ---------- */

static void update_board_io(const game_t *g) {
    /* 7-Segment: SW0=1 tampilkan siklus game_update (heksa), SW0=0 tampilkan skor */
    if (sw_read() & 1u) {
        seg7_hex((uint16_t)(g->update_cycles & 0xFFFFu));
    } else {
        score_show(g->score1, g->score2);
    }

    /* LED 16-bit: kilat saat poin baru; bar skor kiri (LED15..9), kanan (LED6..0),
       dan LED tengah (LED8..7) menyala saat match-point / perpanjangan deuce */
    if (g->score_flash > 0) {
        led_set((g->score_flash & 4) ? 0xFFFFu : 0x0000u);
    } else {
        uint16_t leds = 0u;
        int is_deuce = (g->rule == RULE_KOMPETISI && g->win_target > WIN_SCORE_COMP);
        int i;
        for (i = 0; i < g->score1 && i < 7; i++) {
            leds |= (uint16_t)(1u << (15 - i));
        }
        for (i = 0; i < g->score2 && i < 7; i++) {
            leds |= (uint16_t)(1u << i);
        }
        if (g->score1 >= (g->win_target - 1) || is_deuce) {
            leds |= (uint16_t)(1u << 8);
        }
        if (g->score2 >= (g->win_target - 1) || is_deuce) {
            leds |= (uint16_t)(1u << 7);
        }
        led_set(leds);
    }
}

static void reset_ball(game_t *g, int dir_right) {
    uint16_t r = rand16();
    int init_vy = 10 + (int)(r & 7u); /* 10..17 fixed-point */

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

static void start_match(game_t *g) {
    int center_p = ARENA_TOP + (((ARENA_BOT - ARENA_TOP) - PADDLE_H) >> 1);
    g->score1 = 0;
    g->score2 = 0;
    g->win_target = (g->rule == RULE_KOMPETISI) ? WIN_SCORE_COMP : WIN_SCORE_NORM;
    g->winner = 0;
    g->p1_y = center_p;
    g->p2_y = center_p;
    g->p1_yf = center_p << FP_SHIFT;
    g->p2_yf = center_p << FP_SHIFT;
    g->p1_flash = 0;
    g->p2_flash = 0;
    g->score_flash = 0;
    g->pause_idx = 0;

    /* Reset seluruh slot & status efek skill */
    g->p1_slots[0] = SKILL_NONE;
    g->p1_slots[1] = SKILL_NONE;
    g->p2_slots[0] = SKILL_NONE;
    g->p2_slots[1] = SKILL_NONE;
    g->ind_active = 0;
    g->ind_timer = 75; /* Indikator pertama muncul 1.25 detik setelah mulai */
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

/* ---------- 4 Fungsi Utama Kerangka Kit ---------- */

static void game_init(game_t *g) {
    g->state = ST_MENU;
    g->mode = MODE_1P_CPU;
    g->rule = RULE_KOMPETISI;  /* Default: KOMPETISI (11+Deuce), bisa pilih NORMAL (7pt) */
    g->bot_diff = DIFF_NORMAL; /* Pilihan: EASY, NORMAL, HARD, GOD */
    g->sens_idx = 1;           /* Default: NORMAL */
    g->ball_col_idx = 0;       /* Default: KUNING */
    g->menu_idx = 0;
    g->pause_idx = 0;

    g->score1 = 0;
    g->score2 = 0;
    g->win_target = WIN_SCORE_COMP;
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

static void game_input(game_t *g) {
    if (g->state == ST_MENU) {
        int dir = 0;
        if (key_pressed(KEY_UP) || key_pressed(KEY_W)) {
            g->menu_idx = cycle_val(g->menu_idx, -1, MENU_OPT_CNT);
        } else if (key_pressed(KEY_DOWN) || key_pressed(KEY_S)) {
            g->menu_idx = cycle_val(g->menu_idx, 1, MENU_OPT_CNT);
        }

        if (key_pressed(KEY_LEFT))  dir = -1;
        if (key_pressed(KEY_RIGHT)) dir = 1;

        if (dir != 0) {
            if (g->menu_idx == 0) {
                g->mode = (g->mode == MODE_1P_CPU) ? MODE_2P_VS : MODE_1P_CPU;
            } else if (g->menu_idx == 1) {
                g->rule = (g->rule == RULE_KOMPETISI) ? RULE_NORMAL : RULE_KOMPETISI;
            } else if (g->menu_idx == 2) {
                g->mode = MODE_1P_CPU;
                g->bot_diff = cycle_val(g->bot_diff, dir, BOT_DIFF_COUNT);
            } else if (g->menu_idx == 3) {
                g->sens_idx = cycle_val(g->sens_idx, dir, SENS_COUNT);
            } else if (g->menu_idx == 4) {
                g->ball_col_idx = cycle_val(g->ball_col_idx, dir, BALL_COL_COUNT);
            }
        }

        if (key_pressed(KEY_ENTER)) {
            if (g->menu_idx == 1) {
                g->rule = (g->rule == RULE_KOMPETISI) ? RULE_NORMAL : RULE_KOMPETISI;
            } else if (g->menu_idx == 2) {
                g->mode = MODE_1P_CPU;
                g->bot_diff = cycle_val(g->bot_diff, 1, BOT_DIFF_COUNT);
            } else if (g->menu_idx == 3) {
                g->sens_idx = cycle_val(g->sens_idx, 1, SENS_COUNT);
            } else if (g->menu_idx == 4) {
                g->ball_col_idx = cycle_val(g->ball_col_idx, 1, BALL_COL_COUNT);
            } else {
                start_match(g);
            }
        } else if (key_pressed(KEY_SPACE)) {
            start_match(g);
        }
        return;
    }

    if (g->state == ST_PLAY) {
        /* Tombol P atau Enter (sekaligus btnC di Basys 3) membuka Menu Pause */
        if (key_pressed(KEY_P) || key_pressed(KEY_ENTER)) {
            g->pause_idx = 0;
            g->in_p1_up = 0;
            g->in_p1_dn = 0;
            g->in_p2_up = 0;
            g->in_p2_dn = 0;
            g->state = ST_PAUSE;
            return;
        }

        /* Aktivasi 2 Slot Skill Pemain 1 (A = Slot 1, D = Slot 2) */
        if (key_pressed(KEY_A)) {
            activate_player_skill(g, 1, 0);
        }
        if (key_pressed(KEY_D)) {
            activate_player_skill(g, 1, 1);
        }

        /* Aktivasi 2 Slot Skill Pemain 2 (LEFT = Slot 1, RIGHT = Slot 2) */
        if (g->mode == MODE_2P_VS) {
            if (key_pressed(KEY_LEFT)) {
                activate_player_skill(g, 2, 0);
            }
            if (key_pressed(KEY_RIGHT)) {
                activate_player_skill(g, 2, 1);
            }
        }

        /* Pembacaan simultan gerak raket: key_down() membaca bitmap status 256-bit */
        g->in_p1_up = key_down(KEY_W);
        g->in_p1_dn = key_down(KEY_S);
        g->in_p2_up = key_down(KEY_UP);
        g->in_p2_dn = key_down(KEY_DOWN);
        return;
    }

    if (g->state == ST_PAUSE) {
        int dir = 0;
        /* Pintasan P langsung melanjutkan permainan */
        if (key_pressed(KEY_P)) {
            g->state = ST_PLAY;
            return;
        }
        if (key_pressed(KEY_UP) || key_pressed(KEY_W)) {
            g->pause_idx = cycle_val(g->pause_idx, -1, PAUSE_OPT_CNT);
        } else if (key_pressed(KEY_DOWN) || key_pressed(KEY_S)) {
            g->pause_idx = cycle_val(g->pause_idx, 1, PAUSE_OPT_CNT);
        }

        if (key_pressed(KEY_LEFT))  dir = -1;
        if (key_pressed(KEY_RIGHT)) dir = 1;

        if (dir != 0) {
            if (g->pause_idx == 1 && g->mode == MODE_1P_CPU) {
                g->bot_diff = cycle_val(g->bot_diff, dir, BOT_DIFF_COUNT);
            } else if (g->pause_idx == 2) {
                g->sens_idx = cycle_val(g->sens_idx, dir, SENS_COUNT);
            } else if (g->pause_idx == 3) {
                g->ball_col_idx = cycle_val(g->ball_col_idx, dir, BALL_COL_COUNT);
            }
        }

        if (key_pressed(KEY_ENTER)) {
            if (g->pause_idx == 0) {
                g->state = ST_PLAY;
            } else if (g->pause_idx == 1 && g->mode == MODE_1P_CPU) {
                g->bot_diff = cycle_val(g->bot_diff, 1, BOT_DIFF_COUNT);
            } else if (g->pause_idx == 2) {
                g->sens_idx = cycle_val(g->sens_idx, 1, SENS_COUNT);
            } else if (g->pause_idx == 3) {
                g->ball_col_idx = cycle_val(g->ball_col_idx, 1, BALL_COL_COUNT);
            } else if (g->pause_idx == 4) {
                start_match(g);
            } else {
                g->state = ST_MENU;
            }
        } else if (key_pressed(KEY_SPACE)) {
            g->state = ST_MENU;
        }
        return;
    }

    if (g->state == ST_GAMEOVER) {
        if (key_pressed(KEY_ENTER)) {
            start_match(g);
        } else if (key_pressed(KEY_SPACE)) {
            g->state = ST_MENU;
        }
    }
}

/* Prediksi koordinat Y tengah bola saat tiba di raket kanan (tanpa kali/bagi) */
static int predict_ball_landing_cy(const game_t *g) {
    int sim_x = g->bx;
    int sim_y = g->by;
    int sim_vy = g->vy;
    int min_by = ARENA_TOP << FP_SHIFT;
    int max_by = (ARENA_BOT - BALL_SZ) << FP_SHIFT;
    int guard = 0;

    while (((sim_x >> FP_SHIFT) + BALL_SZ) < P2_X && guard < 160) {
        sim_x += g->vx;
        sim_y += sim_vy;
        if (sim_y < min_by) {
            sim_y = min_by;
            sim_vy = -sim_vy;
        } else if (sim_y > max_by) {
            sim_y = max_by;
            sim_vy = -sim_vy;
        }
        guard++;
    }
    return (sim_y >> FP_SHIFT) + (BALL_SZ >> 1);
}

/* AI BOT 4 Tingkat: EASY -> NORMAL -> HARD -> GOD + Penggunaan Skill */
static void update_cpu_paddle(game_t *g) {
    int p2_h = get_p2_height(g);
    int arena_mid = ARENA_TOP + ((ARENA_BOT - ARENA_TOP) >> 1);
    int bx_px = g->bx >> FP_SHIFT;
    int ball_cy = (g->by >> FP_SHIFT) + (BALL_SZ >> 1);
    int target_cy = arena_mid;
    int bot_spd = 30;
    int target_yf;
    int diff_yf;

    /* Logika BOT menggunakan skill yang tersimpan di Slot 1 / Slot 2 */
    if (g->serve_timer == 0) {
        int s;
        for (s = 0; s < SKILL_SLOTS; s++) {
            int sk = g->p2_slots[s];
            if (sk == SKILL_NONE) continue;
            if (g->bot_diff == DIFF_EASY && (g->tick & 127u) != 0u) continue;
            if (g->bot_diff == DIFF_NORMAL && (g->tick & 31u) != 0u) continue;

            if ((sk == SKILL_WALL || sk == SKILL_BIG_PAD) && g->vx > 0 && bx_px > 95) {
                activate_player_skill(g, 2, s);
                break;
            } else if ((sk == SKILL_FIREBALL || sk == SKILL_FREEZE ||
                        sk == SKILL_SHRINK || sk == SKILL_ZIGZAG) &&
                       g->vx < 0 && bx_px < 120) {
                activate_player_skill(g, 2, s);
                break;
            }
        }
    }

    if (g->bot_diff == DIFF_EASY) {
        if ((g->tick & 3u) == 0u) {
            return;
        }
        if (g->vx > 0 && bx_px > 78) {
            int wobble = ((int)((g->tick >> 4) & 3u)) - 1;
            bot_spd = 24;
            target_cy = ball_cy + wobble;
        } else {
            bot_spd = 12;
            target_cy = arena_mid;
        }
    } else if (g->bot_diff == DIFF_NORMAL) {
        if ((g->tick & 3u) == 0u) {
            return;
        }
        if (g->vx > 0 && bx_px > 68) {
            int jitter = ((int)((g->tick >> 5) & 1u)) ? 1 : -1;
            bot_spd = 30;
            target_cy = ball_cy + jitter;
        } else {
            bot_spd = 14;
            target_cy = arena_mid;
        }
    } else if (g->bot_diff == DIFF_HARD) {
        bot_spd = 46;
        if (g->vx > 0) {
            int land_cy = predict_ball_landing_cy(g);
            int p1_cy = g->p1_y + (get_p1_height(g) >> 1);
            target_cy = (p1_cy < arena_mid) ? (land_cy - 4) : (land_cy + 4);
        } else {
            target_cy = arena_mid;
        }
    } else {
        bot_spd = 64;
        if (g->vx > 0) {
            int land_cy = predict_ball_landing_cy(g);
            int p1_cy = g->p1_y + (get_p1_height(g) >> 1);
            target_cy = (p1_cy < arena_mid) ? (land_cy - 7) : (land_cy + 7);
        } else {
            target_cy = arena_mid + ((ball_cy - arena_mid) >> 1);
        }
    }

    target_yf = (target_cy - (p2_h >> 1)) << FP_SHIFT;
    diff_yf = target_yf - g->p2_yf;

    if (diff_yf > bot_spd) {
        g->p2_yf += bot_spd;
    } else if (diff_yf < -bot_spd) {
        g->p2_yf -= bot_spd;
    } else {
        g->p2_yf = target_yf;
    }
}

static void push_ball_trail(game_t *g, int px, int py) {
    int i;
    for (i = TRAIL_LEN - 1; i > 0; i--) {
        g->trail_x[i] = g->trail_x[i - 1];
        g->trail_y[i] = g->trail_y[i - 1];
    }
    g->trail_x[0] = px;
    g->trail_y[0] = py;
    if (g->trail_len < TRAIL_LEN) {
        g->trail_len++;
    }
}

static void game_update(game_t *g) {
    uint32_t t0 = timer_read();
    int p1_h;
    int p2_h;
    int min_yf = ARENA_TOP << FP_SHIFT;
    int max_yf1;
    int max_yf2;
    int pad_spd = SENS_SPEEDS[g->sens_idx];
    g->tick++;

    /* Saat ST_PAUSE, ST_MENU, atau ST_GAMEOVER, fisika berhenti total */
    if (g->state != ST_PLAY) {
        update_board_io(g);
        g->update_cycles = timer_read() - t0;
        return;
    }

    if (g->p1_flash > 0) g->p1_flash--;
    if (g->p2_flash > 0) g->p2_flash--;
    if (g->score_flash > 0) g->score_flash--;
    if (g->skill_banner_timer > 0) g->skill_banner_timer--;

    /* Perbarui durasi seluruh efek skill */
    if (g->p1_wall_timer > 0) g->p1_wall_timer--;
    if (g->p2_wall_timer > 0) g->p2_wall_timer--;
    if (g->p1_freeze_timer > 0) g->p1_freeze_timer--;
    if (g->p2_freeze_timer > 0) g->p2_freeze_timer--;
    if (g->zigzag_timer > 0) g->zigzag_timer--;

    if (g->p1_size_timer > 0) {
        g->p1_size_timer--;
        if (g->p1_size_timer == 0) g->p1_size_mod = 0;
    }
    if (g->p2_size_timer > 0) {
        g->p2_size_timer--;
        if (g->p2_size_timer == 0) g->p2_size_mod = 0;
    }

    p1_h = get_p1_height(g);
    p2_h = get_p2_height(g);
    max_yf1 = (ARENA_BOT - p1_h) << FP_SHIFT;
    max_yf2 = (ARENA_BOT - p2_h) << FP_SHIFT;

    /* 1. Gerakkan Raket Kiri (P1) jika tidak dibekukan */
    if (g->p1_freeze_timer == 0) {
        if (g->in_p1_up) g->p1_yf -= pad_spd;
        if (g->in_p1_dn) g->p1_yf += pad_spd;
    }
    g->p1_yf = iclamp(g->p1_yf, min_yf, max_yf1);
    g->p1_y = g->p1_yf >> FP_SHIFT;

    /* 2. Gerakkan Raket Kanan (P2 atau BOT) jika tidak dibekukan */
    if (g->p2_freeze_timer == 0) {
        if (g->mode == MODE_2P_VS) {
            if (g->in_p2_up) g->p2_yf -= pad_spd;
            if (g->in_p2_dn) g->p2_yf += pad_spd;
        } else {
            update_cpu_paddle(g);
        }
    }
    g->p2_yf = iclamp(g->p2_yf, min_yf, max_yf2);
    g->p2_y = g->p2_yf >> FP_SHIFT;

    /* 3. Jeda singkat saat servis agar pemain siap */
    if (g->serve_timer > 0) {
        g->serve_timer--;
        update_board_io(g);
        g->update_cycles = timer_read() - t0;
        return;
    }

    /* Kelola kemunculan indikator skill di tengah arena */
    if (!g->ind_active) {
        if (g->ind_timer > 0) {
            g->ind_timer--;
        } else {
            spawn_skill_indicator(g);
        }
    }

    /* Efek Zig-Zag: balikkan arah vertikal secara periodik */
    if (g->zigzag_timer > 0 && ((g->tick & 15u) == 0u)) {
        g->vy = -g->vy;
    }

    /* Simpan titik jejak bola tiap 2 frame agar jarak trail rapi */
    if ((g->tick & 1u) == 0u) {
        push_ball_trail(g, g->bx >> FP_SHIFT, g->by >> FP_SHIFT);
    }

    /* 4. Perbarui posisi bola */
    g->bx += g->vx;
    g->by += g->vy;

    /* 5. Pantulan dinding atas & bawah */
    if (g->by < (ARENA_TOP << FP_SHIFT)) {
        g->by = (ARENA_TOP << FP_SHIFT);
        g->vy = -g->vy;
    } else if (g->by > ((ARENA_BOT - BALL_SZ) << FP_SHIFT)) {
        g->by = ((ARENA_BOT - BALL_SZ) << FP_SHIFT);
        g->vy = -g->vy;
    }

    int bx = g->bx >> FP_SHIFT;
    int by = g->by >> FP_SHIFT;

    /* 5b. Cek tabrakan bola dengan indikator skill (syarat: sudah dipukul pemain terakhir) */
    if (g->ind_active && g->last_hitter != 0 &&
        (bx + BALL_SZ) >= g->ind_x && bx <= (g->ind_x + IND_SZ) &&
        (by + BALL_SZ) >= g->ind_y && by <= (g->ind_y + IND_SZ)) {
        int new_sk = pick_random_skill();
        store_player_skill(g, g->last_hitter, new_sk);
        g->ind_active = 0;
        g->ind_timer = 180; /* Muncul lagi setelah 3 detik */
    }

    /* 6. Tabrakan Raket Kiri (P1) */
    if (g->vx < 0 &&
        bx >= P1_X && bx <= (P1_X + PADDLE_W) &&
        (by + BALL_SZ) >= g->p1_y && by <= (g->p1_y + p1_h)) {

        g->bx = (P1_X + PADDLE_W) << FP_SHIFT;
        int spd = -g->vx + VX_STEP;
        if (g->fire_active) {
            spd = FIRE_VX;
        } else if (spd > MAX_VX) {
            spd = MAX_VX;
        }
        g->vx = spd;

        /* Sudut pantulan proporsional titik kena (diff * 3 tanpa perkalian) */
        int diff = (by + (BALL_SZ >> 1)) - (g->p1_y + (p1_h >> 1));
        int nvy = (diff << 1) + diff;
        if (nvy == 0) nvy = (rand16() & 1u) ? 6 : -6;
        g->vy = iclamp(nvy, -MAX_VY, MAX_VY);
        g->p1_flash = 8;
        g->last_hitter = 1;
        g->rally++;
    }

    /* 7. Tabrakan Raket Kanan (P2 / BOT) */
    if (g->vx > 0 &&
        (bx + BALL_SZ) >= P2_X && (bx + BALL_SZ) <= (P2_X + PADDLE_W) &&
        (by + BALL_SZ) >= g->p2_y && by <= (g->p2_y + p2_h)) {

        g->bx = (P2_X - BALL_SZ) << FP_SHIFT;
        int spd = g->vx + VX_STEP;
        if (g->fire_active) {
            spd = FIRE_VX;
        } else if (spd > MAX_VX) {
            spd = MAX_VX;
        }
        g->vx = -spd;

        int diff = (by + (BALL_SZ >> 1)) - (g->p2_y + (p2_h >> 1));
        int nvy = (diff << 1) + diff;
        if (nvy == 0) nvy = (rand16() & 1u) ? 6 : -6;
        g->vy = iclamp(nvy, -MAX_VY, MAX_VY);
        g->p2_flash = 8;
        g->last_hitter = 2;
        g->rally++;
    }

    /* 7b. Pantulan Dinding Pelindung Gawang Penuh (Skill WALL) */
    if (g->p1_wall_timer > 0 && g->vx < 0 && g->bx <= (3 << FP_SHIFT)) {
        g->bx = (3 << FP_SHIFT);
        g->vx = -g->vx;
        g->last_hitter = 1;
    }
    if (g->p2_wall_timer > 0 && g->vx > 0 && g->bx >= ((SCREEN_W - 3 - BALL_SZ) << FP_SHIFT)) {
        g->bx = ((SCREEN_W - 3 - BALL_SZ) << FP_SHIFT);
        g->vx = -g->vx;
        g->last_hitter = 2;
    }

    /* 8. Cek gol sesuai aturan: NORMAL (7 poin menang) vs KOMPETISI (11 poin + Deuce) */
    if (g->bx <= 0) {
        int pts = g->fire_active ? 2 : 1;
        g->score2 += pts;
        if (g->score2 > MAX_SCORE_CAP) g->score2 = MAX_SCORE_CAP;
        g->score_flash = 16;
        if (g->rule == RULE_NORMAL) {
            if (g->score2 >= WIN_SCORE_NORM) {
                g->winner = 2;
                g->state = ST_GAMEOVER;
            } else {
                reset_ball(g, 0);
            }
        } else {
            if (g->score2 >= g->win_target) {
                if ((g->score2 - g->score1) >= 2 || g->score2 >= MAX_SCORE_CAP) {
                    g->winner = 2;
                    g->state = ST_GAMEOVER;
                } else {
                    g->win_target = g->score2 + 1;
                    reset_ball(g, 0);
                }
            } else {
                reset_ball(g, 0);
            }
        }
    } else if (g->bx >= ((SCREEN_W - BALL_SZ) << FP_SHIFT)) {
        int pts = g->fire_active ? 2 : 1;
        g->score1 += pts;
        if (g->score1 > MAX_SCORE_CAP) g->score1 = MAX_SCORE_CAP;
        g->score_flash = 16;
        if (g->rule == RULE_NORMAL) {
            if (g->score1 >= WIN_SCORE_NORM) {
                g->winner = 1;
                g->state = ST_GAMEOVER;
            } else {
                reset_ball(g, 1);
            }
        } else {
            if (g->score1 >= g->win_target) {
                if ((g->score1 - g->score2) >= 2 || g->score1 >= MAX_SCORE_CAP) {
                    g->winner = 1;
                    g->state = ST_GAMEOVER;
                } else {
                    g->win_target = g->score1 + 1;
                    reset_ball(g, 1);
                }
            } else {
                reset_ball(g, 1);
            }
        }
    }

    update_board_io(g);
    g->update_cycles = timer_read() - t0;
}

/* ---------- Komponen Grafis Retro-HD & Ikon Pixel-Art Skill ---------- */

static void draw_retro_border(uint8_t outer_col, uint8_t accent_col) {
    fb_frame(2, 2, SCREEN_W - 4, SCREEN_H - 4, outer_col);
    fb_frame(5, 5, SCREEN_W - 10, SCREEN_H - 10, COL_NAVY);

    /* Ornamen sudut 4 penjuru */
    fb_rect(2, 2, 6, 2, accent_col);
    fb_rect(2, 2, 2, 6, accent_col);
    fb_rect(SCREEN_W - 8, 2, 6, 2, accent_col);
    fb_rect(SCREEN_W - 4, 2, 2, 6, accent_col);

    fb_rect(2, SCREEN_H - 4, 6, 2, accent_col);
    fb_rect(2, SCREEN_H - 8, 2, 6, accent_col);
    fb_rect(SCREEN_W - 8, SCREEN_H - 4, 6, 2, accent_col);
    fb_rect(SCREEN_W - 4, SCREEN_H - 8, 2, 6, accent_col);
}

/* Gambar Ikon Pixel-Art Mini 7x7 px untuk masing-masing dari 6 Skill */
static void draw_skill_icon(int x, int y, int skill_id) {
    if (skill_id == SKILL_FIREBALL) {
        /* Logo Api Kecil: lidah api merah luar + inti kuning-putih */
        fb_rect(x + 3, y,     1, 1, COL_RED);
        fb_rect(x + 2, y + 1, 3, 1, COL_RED);
        fb_rect(x + 3, y + 1, 1, 1, COL_YELLOW);
        fb_rect(x + 1, y + 2, 5, 3, COL_RED);
        fb_rect(x + 2, y + 2, 3, 3, COL_YELLOW);
        fb_rect(x + 3, y + 3, 1, 2, COL_WHITE);
        fb_rect(x,     y + 4, 7, 1, COL_RED);
        fb_rect(x + 1, y + 5, 5, 1, COL_RED);
        fb_rect(x + 2, y + 5, 3, 1, COL_YELLOW);
        fb_rect(x + 2, y + 6, 3, 1, COL_RED);
    } else if (skill_id == SKILL_WALL) {
        /* Logo Tembok Bata / Perisai Gawang Penuh */
        fb_rect(x,     y,     7, 7, COL_GOLD);
        fb_rect(x,     y + 2, 7, 1, COL_P2_DARK);
        fb_rect(x,     y + 5, 7, 1, COL_P2_DARK);
        fb_rect(x + 3, y,     1, 2, COL_P2_DARK);
        fb_rect(x + 1, y + 3, 1, 2, COL_P2_DARK);
        fb_rect(x + 5, y + 3, 1, 2, COL_P2_DARK);
        fb_rect(x + 3, y + 6, 1, 1, COL_P2_DARK);
    } else if (skill_id == SKILL_BIG_PAD) {
        /* Logo Raket Raksasa + Panah Ekspansi Atas-Bawah */
        fb_rect(x + 2, y,     3, 7, COL_GREEN);
        fb_rect(x + 2, y,     3, 1, COL_WHITE);
        fb_rect(x + 2, y + 6, 3, 1, COL_WHITE);
        fb_rect(x,     y + 1, 1, 1, COL_YELLOW);
        fb_rect(x + 6, y + 1, 1, 1, COL_YELLOW);
        fb_rect(x,     y + 5, 1, 1, COL_YELLOW);
        fb_rect(x + 6, y + 5, 1, 1, COL_YELLOW);
    } else if (skill_id == SKILL_FREEZE) {
        /* Logo Kristal Es / Kepingan Salju */
        fb_rect(x + 3, y,     1, 7, COL_P1);
        fb_rect(x,     y + 3, 7, 1, COL_P1);
        fb_rect(x + 1, y + 1, 1, 1, COL_P1);
        fb_rect(x + 5, y + 1, 1, 1, COL_P1);
        fb_rect(x + 1, y + 5, 1, 1, COL_P1);
        fb_rect(x + 5, y + 5, 1, 1, COL_P1);
        fb_rect(x + 3, y + 2, 1, 3, COL_WHITE);
        fb_rect(x + 2, y + 3, 3, 1, COL_WHITE);
    } else if (skill_id == SKILL_SHRINK) {
        /* Logo Panah Mengecil ke Dalam */
        fb_rect(x + 2, y + 2, 3, 3, COL_MAGENTA);
        fb_rect(x + 3, y,     1, 2, COL_WHITE);
        fb_rect(x + 2, y,     3, 1, COL_WHITE);
        fb_rect(x + 3, y + 5, 1, 2, COL_WHITE);
        fb_rect(x + 2, y + 6, 3, 1, COL_WHITE);
    } else if (skill_id == SKILL_ZIGZAG) {
        /* Logo Petir / Lintasan Zig-Zag */
        fb_rect(x + 4, y,     2, 1, COL_YELLOW);
        fb_rect(x + 3, y + 1, 2, 1, COL_YELLOW);
        fb_rect(x + 2, y + 2, 2, 1, COL_WHITE);
        fb_rect(x + 1, y + 3, 5, 1, COL_YELLOW);
        fb_rect(x + 3, y + 4, 2, 1, COL_WHITE);
        fb_rect(x + 2, y + 5, 2, 1, COL_YELLOW);
        fb_rect(x + 1, y + 6, 2, 1, COL_YELLOW);
    } else {
        /* Slot kosong: titik redup di tengah */
        fb_rect(x + 3, y + 3, 1, 1, COL_DARK_GRAY);
    }
}

static void draw_ball_hd(int x, int y, uint8_t col, int blink_white, int is_fire, uint32_t tick) {
    uint8_t c = blink_white ? COL_WHITE : col;
    if (is_fire) {
        c = (tick & 2u) ? COL_RED : COL_YELLOW;
        /* Percikan api kecil di sekitar bola saat Fireball aktif */
        if (tick & 4u) {
            fb_rect(x + 1, y - 1, 1, 1, COL_RED);
            fb_rect(x + 2, y + 4, 1, 1, COL_GOLD);
        } else {
            fb_rect(x + 2, y - 1, 1, 1, COL_GOLD);
            fb_rect(x + 1, y + 4, 1, 1, COL_RED);
        }
    }
    fb_rect(x + 1, y, 2, 4, c);
    fb_rect(x, y + 1, 4, 2, c);
    fb_rect(x + 1, y + 1, 1, 1, COL_WHITE);
}

/* Kotak Misteri (?) di tengah arena untuk mengambil skill */
static void draw_skill_indicator(int x, int y, int last_hitter, uint32_t tick) {
    uint8_t outer = (tick & 8u) ? COL_GOLD : COL_WHITE;
    uint8_t inner = COL_YELLOW;
    if (last_hitter == 1) {
        inner = COL_P1;
    } else if (last_hitter == 2) {
        inner = COL_P2;
    }
    fb_frame(x, y, IND_SZ, IND_SZ, outer);
    fb_rect(x + 1, y + 1, IND_SZ - 2, IND_SZ - 2, COL_NAVY);

    /* Ikon tanda tanya (?) di dalam kotak */
    fb_rect(x + 3, y + 2, 4, 1, inner);
    fb_rect(x + 6, y + 3, 1, 2, inner);
    fb_rect(x + 4, y + 4, 2, 1, inner);
    fb_rect(x + 4, y + 5, 1, 1, inner);
    fb_rect(x + 4, y + 7, 1, 1, COL_WHITE);
}

static void draw_paddle_hd(int x, int y, int h, int is_left, int is_bot,
                           int bot_diff, int flash, int frozen) {
    uint8_t main_c = is_left ? COL_P1 : (is_bot ? BOT_COLS[bot_diff] : COL_P2);
    uint8_t dark_c = is_left ? COL_P1_DARK : COL_P2_DARK;
    uint8_t cap_c  = (is_bot && bot_diff == DIFF_GOD) ? COL_GOLD : COL_WALL;
    int mid_y = y + (h >> 1);

    if (frozen) {
        main_c = COL_P1;
        dark_c = COL_WHITE;
        cap_c  = COL_WHITE;
    }

    if (flash > 0) {
        fb_rect(x, y, PADDLE_W, h, COL_WHITE);
        if (h > 4) {
            fb_rect(x + 2, y + 2, 1, h - 4, main_c);
        }
        return;
    }

    if (h > 4) {
        fb_rect(x, y + 2, PADDLE_W, h - 4, main_c);
    }

    if (is_left) {
        if (h > 4) fb_rect(x, y + 2, 1, h - 4, dark_c);
        if (h > 8) fb_rect(x + 4, y + 4, 1, h - 8, COL_WHITE);
    } else {
        if (h > 4) fb_rect(x + 4, y + 2, 1, h - 4, dark_c);
        if (h > 8) fb_rect(x, y + 4, 1, h - 8, (is_bot && bot_diff == DIFF_GOD) ? COL_GOLD : COL_WHITE);
    }

    fb_rect(x, y, PADDLE_W, 2, cap_c);
    fb_rect(x, y + h - 2, PADDLE_W, 2, cap_c);
    fb_rect(x + 1, y, 3, 1, COL_WHITE);
    fb_rect(x + 1, y + h - 1, 3, 1, dark_c);

    if (h >= 12) {
        fb_rect(x + 1, mid_y - 1, 3, 1, dark_c);
        fb_rect(x + 1, mid_y + 1, 3, 1, dark_c);
    }
}

static void draw_court_markings(void) {
    int y;
    for (y = ARENA_TOP + 2; y <= ARENA_BOT - 6; y += 8) {
        fb_rect(79, y, 2, 4, COL_NET);
    }

    /* Ornamen oktagon tengah arena (disesuaikan untuk ARENA_BOT = 108) */
    fb_rect(75, 51, 10, 1, COL_NAVY);
    fb_rect(75, 72, 10, 1, COL_NAVY);
    fb_rect(69, 57, 1, 10, COL_NAVY);
    fb_rect(90, 57, 1, 10, COL_NAVY);

    fb_rect(72, 53, 3, 1, COL_NAVY);
    fb_rect(70, 55, 2, 2, COL_NAVY);
    fb_rect(85, 53, 3, 1, COL_NAVY);
    fb_rect(88, 55, 2, 2, COL_NAVY);
    fb_rect(72, 70, 3, 1, COL_NAVY);
    fb_rect(70, 67, 2, 2, COL_NAVY);
    fb_rect(85, 70, 3, 1, COL_NAVY);
    fb_rect(88, 67, 2, 2, COL_NAVY);

    fb_rect(79, 61, 2, 2, COL_WALL);
}

static void draw_arena_walls(void) {
    int x;
    fb_rect(0, ARENA_TOP - 2, SCREEN_W, 1, COL_WALL);
    fb_rect(0, ARENA_TOP - 1, SCREEN_W, 1, COL_WHITE);

    fb_rect(0, ARENA_BOT, SCREEN_W, 1, COL_WHITE);
    fb_rect(0, ARENA_BOT + 1, SCREEN_W, 1, COL_WALL);

    for (x = 8; x < SCREEN_W; x += 16) {
        fb_rect(x, ARENA_TOP - 2, 2, 1, COL_NAVY);
        fb_rect(x, ARENA_BOT + 1, 2, 1, COL_NAVY);
    }
    fb_rect(0, ARENA_TOP - 2, 14, 1, COL_P1);
    fb_rect(0, ARENA_BOT + 1, 14, 1, COL_P1);
    fb_rect(SCREEN_W - 14, ARENA_TOP - 2, 14, 1, COL_P2);
    fb_rect(SCREEN_W - 14, ARENA_BOT + 1, 14, 1, COL_P2);
}

/* Bilah HUD 2 Slot Skill per Pemain + Ikon Pixel-Art 7x7 di bagian bawah layar */
static void draw_skill_slots_hud(const game_t *g) {
    int s0_p1 = g->p1_slots[0];
    int s1_p1 = g->p1_slots[1];
    int s0_p2 = g->p2_slots[0];
    int s1_p2 = g->p2_slots[1];

    fb_rect(0, 110, SCREEN_W, 10, COL_BG);

    /* Slot 1 & 2 Pemain 1 (Tombol A & D + Ikon Mini + Tag) */
    fb_frame(1, 110, 36, 10, (s0_p1 != SKILL_NONE) ? SKILL_INFO[s0_p1].col : COL_DARK_GRAY);
    fb_text(3, 112, "A", COL_P1);
    draw_skill_icon(9, 111, s0_p1);
    fb_text(17, 112, SKILL_INFO[s0_p1].tag, SKILL_INFO[s0_p1].col);

    fb_frame(38, 110, 36, 10, (s1_p1 != SKILL_NONE) ? SKILL_INFO[s1_p1].col : COL_DARK_GRAY);
    fb_text(40, 112, "D", COL_P1);
    draw_skill_icon(46, 111, s1_p1);
    fb_text(54, 112, SKILL_INFO[s1_p1].tag, SKILL_INFO[s1_p1].col);

    /* Label Tengah */
    fb_text(75, 112, "SK", COL_GOLD);

    /* Slot 1 & 2 Pemain 2 / BOT (Tombol LEFT & RIGHT + Ikon Mini + Tag) */
    fb_frame(87, 110, 36, 10, (s0_p2 != SKILL_NONE) ? SKILL_INFO[s0_p2].col : COL_DARK_GRAY);
    fb_text(89, 112, "<", COL_P2);
    draw_skill_icon(95, 111, s0_p2);
    fb_text(103, 112, SKILL_INFO[s0_p2].tag, SKILL_INFO[s0_p2].col);

    fb_frame(124, 110, 36, 10, (s1_p2 != SKILL_NONE) ? SKILL_INFO[s1_p2].col : COL_DARK_GRAY);
    fb_text(126, 112, ">", COL_P2);
    draw_skill_icon(132, 111, s1_p2);
    fb_text(140, 112, SKILL_INFO[s1_p2].tag, SKILL_INFO[s1_p2].col);
}

/* Pop-up notifikasi saat pemain mendapatkan skill baru dari indikator */
static void draw_skill_banner(int x, int y, int who, int skill_id) {
    uint8_t border_col = (who == 1) ? COL_P1 : COL_P2;
    fb_rect(x, y, 62, 11, COL_BG);
    fb_frame(x, y, 62, 11, border_col);
    draw_skill_icon(x + 2, y + 2, skill_id);
    fb_text(x + 11, y + 2, SKILL_INFO[skill_id].name, SKILL_INFO[skill_id].col);
}

static void draw_hud_scores(const game_t *g) {
    int i;
    int px;
    int s1x = (g->score1 >= 10) ? 59 : 65;
    int is_deuce = (g->rule == RULE_KOMPETISI && g->win_target > WIN_SCORE_COMP);
    uint8_t box_col = is_deuce ? COL_GOLD : COL_WALL;

    fb_rect(55, 2, 50, 10, COL_BG);
    fb_frame(54, 1, 52, 12, box_col);
    fb_rect(55, 2, 1, 1, COL_GOLD);
    fb_rect(104, 2, 1, 1, COL_GOLD);
    fb_number(s1x, 3, g->score1, COL_P1);
    fb_text(77, 3, ":", COL_GOLD);
    fb_number(86, 3, g->score2, COL_P2);

    fb_rect(16, 2, 37, 10, COL_BG);
    fb_rect(107, 2, 33, 10, COL_BG);

    if (is_deuce) {
        fb_text(19, 3, "DEUCE", COL_GOLD);
        fb_text(109, 3, "M:", COL_GOLD);
        fb_number(122, 3, g->win_target, COL_YELLOW);
    } else if (g->rule == RULE_NORMAL) {
        px = 20;
        for (i = 0; i < WIN_SCORE_NORM; i++) {
            uint8_t c = (i < g->score1) ? COL_P1 : COL_DARK_GRAY;
            fb_rect(px, 5, 3, 4, c);
            px += 4;
        }

        px = 136;
        for (i = 0; i < WIN_SCORE_NORM; i++) {
            uint8_t c = (i < g->score2) ? COL_P2 : COL_DARK_GRAY;
            fb_rect(px, 5, 3, 4, c);
            px -= 4;
        }
    } else {
        px = 18;
        for (i = 0; i < WIN_SCORE_COMP; i++) {
            uint8_t c = (i < g->score1) ? COL_P1 : COL_DARK_GRAY;
            fb_rect(px, 5, 2, 4, c);
            px += 3;
        }

        px = 138;
        for (i = 0; i < WIN_SCORE_COMP; i++) {
            uint8_t c = (i < g->score2) ? COL_P2 : COL_DARK_GRAY;
            fb_rect(px, 5, 2, 4, c);
            px -= 3;
        }
    }
}

static void draw_trophy(int x, int y) {
    fb_rect(x + 2, y, 10, 2, COL_YELLOW);
    fb_rect(x, y + 1, 2, 4, COL_GOLD);
    fb_rect(x + 12, y + 1, 2, 4, COL_GOLD);
    fb_rect(x + 2, y + 2, 10, 5, COL_GOLD);
    fb_rect(x + 4, y + 2, 2, 3, COL_WHITE);
    fb_rect(x + 4, y + 7, 6, 2, COL_GOLD);
    fb_rect(x + 6, y + 9, 2, 3, COL_YELLOW);
    fb_rect(x + 3, y + 12, 8, 2, COL_WALL);
}

/* ---------- Fungsi Gambar per State ---------- */

static void draw_menu_options(const game_t *g) {
    int i;
    int bx;
    uint8_t c0 = (g->menu_idx == 0) ? COL_YELLOW : COL_WALL;
    uint8_t c1 = (g->menu_idx == 1) ? COL_YELLOW : COL_WALL;
    uint8_t c2 = (g->menu_idx == 2) ? COL_YELLOW : COL_WALL;
    uint8_t c3 = (g->menu_idx == 3) ? COL_YELLOW : COL_WALL;
    uint8_t c4 = (g->menu_idx == 4) ? COL_YELLOW : COL_WALL;
    uint8_t c5 = (g->menu_idx == 5) ? COL_GREEN  : COL_WHITE;

    fb_rect(8, 36, 144, 63, COL_BG);
    fb_frame(10, 36, 140, 62, COL_NAVY);

    /* Baris 0: Mode Pemain (1P BOT / 2P VS) */
    if (g->menu_idx == 0) fb_text(14, 38, ">", COL_YELLOW);
    fb_text(22, 38, "MODE", c0);
    fb_text(52, 38, (g->mode == MODE_1P_CPU) ? "< 1P BOT >" : "< 2P VS  >",
            (g->menu_idx == 0) ? COL_WHITE : COL_P1);

    /* Baris 1: Aturan Pertandingan (KOMPETISI 11+ / NORMAL 7 PT) */
    if (g->menu_idx == 1) fb_text(14, 47, ">", COL_YELLOW);
    fb_text(22, 47, "RULE", c1);
    fb_text(52, 47, "<", c1);
    if (g->rule == RULE_KOMPETISI) {
        fb_text(59, 47, "KOMPETISI", COL_GOLD);
        fb_text(116, 47, ">", c1);
        fb_text(126, 47, "11+", COL_YELLOW);
    } else {
        fb_text(59, 47, "NORMAL   ", COL_GREEN);
        fb_text(116, 47, ">", c1);
        fb_text(126, 47, "7PT", COL_P1);
    }

    /* Baris 2: Level Bot (EASY / NORMAL / HARD / GOD) */
    if (g->menu_idx == 2) fb_text(14, 56, ">", COL_YELLOW);
    fb_text(22, 56, "BOT ", c2);
    if (g->mode == MODE_1P_CPU) {
        fb_text(52, 56, "<", c2);
        fb_text(59, 56, BOT_NAMES[g->bot_diff], BOT_COLS[g->bot_diff]);
        fb_text(98, 56, ">", c2);
        bx = 112;
        for (i = 0; i < BOT_DIFF_COUNT; i++) {
            uint8_t bc = (i <= g->bot_diff) ? BOT_COLS[g->bot_diff] : COL_DARK_GRAY;
            fb_rect(bx, 57, 6, 4, bc);
            bx += 8;
        }
    } else {
        fb_text(59, 56, "2P MODE", COL_NET);
    }

    /* Baris 3: Sensitivitas Raket */
    if (g->menu_idx == 3) fb_text(14, 65, ">", COL_YELLOW);
    fb_text(22, 65, "SENS", c3);
    fb_text(52, 65, "<", c3);
    fb_text(59, 65, SENS_NAMES[g->sens_idx], (g->menu_idx == 3) ? COL_WHITE : COL_P2);
    fb_text(98, 65, ">", c3);
    bx = 112;
    for (i = 0; i < SENS_COUNT; i++) {
        uint8_t bc = (i <= g->sens_idx) ? COL_GREEN : COL_DARK_GRAY;
        fb_rect(bx, 66, 6, 4, bc);
        bx += 8;
    }

    /* Baris 4: Warna Bola + Preview */
    if (g->menu_idx == 4) fb_text(14, 74, ">", COL_YELLOW);
    fb_text(22, 74, "BOLA", c4);
    fb_text(52, 74, "<", c4);
    fb_text(59, 74, BALL_PAL[g->ball_col_idx].name, BALL_PAL[g->ball_col_idx].core);
    fb_text(98, 74, ">", c4);

    fb_frame(112, 73, 30, 8, COL_NET);
    fb_rect(116, 76, 2, 2, BALL_PAL[g->ball_col_idx].dim);
    fb_rect(121, 76, 3, 2, BALL_PAL[g->ball_col_idx].mid);
    draw_ball_hd(128, 75, BALL_PAL[g->ball_col_idx].core, 0, 0, 0);

    /* Baris 5: Tombol Mulai */
    if (g->menu_idx == 5) {
        fb_rect(26, 84, 108, 11, COL_NAVY);
        fb_frame(26, 84, 108, 11, COL_GREEN);
    }
    draw_text_center(86, ">> MULAI MAIN <<", c5);
}

static void draw_menu_full(const game_t *g) {
    int x;
    fb_clear(COL_BG);
    draw_retro_border(COL_WALL, COL_P1);

    fb_rect(18, 11, 2, 2, COL_GOLD);
    fb_rect(140, 11, 2, 2, COL_GOLD);

    int w = fb_text_width("PONG", 3);
    int tx = (SCREEN_W - w) >> 1;
    fb_text_big(tx + 2, 8, "PONG", COL_P1_DARK, 3);
    fb_text_big(tx, 6, "PONG", COL_P1, 3);

    /* Identitas Kelompok 04 di bawah judul utama */
    for (x = 14; x < 42; x += 4) fb_rect(x, 31, 2, 1, COL_P2);
    draw_text_center(28, "KELOMPOK 04", COL_GOLD);
    for (x = 118; x < 146; x += 4) fb_rect(x, 31, 2, 1, COL_P2);

    draw_menu_options(g);
    draw_text_center(100, "U/D:PILIH  L/R:UBAH", COL_WALL);
    draw_text_center(107, "SKILL P1:A/D  P2:L/R", COL_GOLD);
}

static void draw_play_full(const game_t *g, render_t *r) {
    int is_bot = (g->mode == MODE_1P_CPU);
    int p1_h = get_p1_height(g);
    int p2_h = get_p2_height(g);
    fb_clear(COL_BG);

    fb_text(2, 3, "P1", COL_P1);
    if (is_bot) {
        fb_text(141, 3, BOT_SHORT[g->bot_diff], BOT_COLS[g->bot_diff]);
    } else {
        fb_text(145, 3, "P2", COL_P2);
    }
    draw_hud_scores(g);
    draw_arena_walls();
    draw_court_markings();
    draw_skill_slots_hud(g);

    r->p1_y = g->p1_y;
    r->p2_y = g->p2_y;
    r->p1_h = p1_h;
    r->p2_h = p2_h;
    r->p1_wall_on = (g->p1_wall_timer > 0);
    r->p2_wall_on = (g->p2_wall_timer > 0);
    r->ind_visible = g->ind_active;
    r->ind_x = g->ind_x;
    r->ind_y = g->ind_y;
    r->banner_visible = 0;
    r->bx = g->bx >> FP_SHIFT;
    r->by = g->by >> FP_SHIFT;
    r->last_s1 = g->score1;
    r->last_s2 = g->score2;
    r->last_target = g->win_target;
    r->last_p1_s0 = g->p1_slots[0];
    r->last_p1_s1 = g->p1_slots[1];
    r->last_p2_s0 = g->p2_slots[0];
    r->last_p2_s1 = g->p2_slots[1];
    r->ball_visible = 1;
    r->trail_count = 0;

    if (r->p1_wall_on) {
        fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_GOLD);
    }
    if (r->p2_wall_on) {
        fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_GOLD);
    }
    if (g->ind_active) {
        draw_skill_indicator(g->ind_x, g->ind_y, g->last_hitter, g->tick);
    }

    draw_paddle_hd(P1_X, r->p1_y, p1_h, 1, 0, 0, g->p1_flash, g->p1_freeze_timer > 0);
    draw_paddle_hd(P2_X, r->p2_y, p2_h, 0, is_bot, g->bot_diff, g->p2_flash, g->p2_freeze_timer > 0);
    draw_ball_hd(r->bx, r->by, BALL_PAL[g->ball_col_idx].core, 0, g->fire_active, g->tick);
}

static void draw_pause_options(const game_t *g) {
    uint8_t c0 = (g->pause_idx == 0) ? COL_GREEN  : COL_WHITE;
    uint8_t c1 = (g->pause_idx == 1) ? COL_YELLOW : COL_WALL;
    uint8_t c2 = (g->pause_idx == 2) ? COL_YELLOW : COL_WALL;
    uint8_t c3 = (g->pause_idx == 3) ? COL_YELLOW : COL_WALL;
    uint8_t c4 = (g->pause_idx == 4) ? COL_P1     : COL_WALL;
    uint8_t c5 = (g->pause_idx == 5) ? COL_RED    : COL_WALL;

    fb_rect(22, 31, 116, 63, COL_BG);

    if (g->pause_idx == 0) fb_text(25, 33, ">", COL_GREEN);
    fb_text(33, 33, "LANJUT MAIN", c0);

    if (g->pause_idx == 1) fb_text(25, 43, ">", COL_YELLOW);
    fb_text(33, 43, "BOT :", c1);
    if (g->mode == MODE_1P_CPU) {
        fb_text(67, 43, "<", c1);
        fb_text(74, 43, BOT_NAMES[g->bot_diff], BOT_COLS[g->bot_diff]);
        fb_text(113, 43, ">", c1);
    } else {
        fb_text(74, 43, "2P MODE", COL_NET);
    }

    if (g->pause_idx == 2) fb_text(25, 53, ">", COL_YELLOW);
    fb_text(33, 53, "SENS:", c2);
    fb_text(67, 53, "<", c2);
    fb_text(74, 53, SENS_NAMES[g->sens_idx], (g->pause_idx == 2) ? COL_WHITE : COL_P2);
    fb_text(113, 53, ">", c2);

    if (g->pause_idx == 3) fb_text(25, 63, ">", COL_YELLOW);
    fb_text(33, 63, "BOLA:", c3);
    fb_text(67, 63, "<", c3);
    fb_text(74, 63, BALL_PAL[g->ball_col_idx].name, BALL_PAL[g->ball_col_idx].core);
    fb_text(113, 63, ">", c3);
    draw_ball_hd(124, 63, BALL_PAL[g->ball_col_idx].core, 0, 0, 0);

    if (g->pause_idx == 4) fb_text(25, 73, ">", COL_P1);
    fb_text(33, 73, "ULANG RONDE", c4);

    if (g->pause_idx == 5) fb_text(25, 83, ">", COL_RED);
    fb_text(33, 83, "KE MENU UTAMA", c5);
}

static void draw_pause_full(const game_t *g) {
    fb_rect(18, 12, 124, 96, COL_BG);
    fb_frame(18, 12, 124, 96, COL_GOLD);
    fb_frame(20, 14, 120, 92, COL_NAVY);
    draw_text_big_center(16, "PAUSE", COL_GOLD, 2);
    fb_rect(26, 29, 108, 1, COL_NET);
    draw_pause_options(g);
    draw_text_center(97, "KELOMPOK 04", COL_GOLD);
}

static void draw_gameover_full(const game_t *g) {
    int s1x = (g->score1 >= 10) ? 61 : 67;
    fb_clear(COL_BG);
    draw_retro_border(COL_RED, COL_GOLD);

    draw_trophy(73, 8);
    draw_text_big_center(24, "GAME OVER", COL_RED, 2);

    if (g->winner == 1) {
        draw_text_center(42, "PEMAIN 1 MENANG!", COL_P1);
    } else if (g->mode == MODE_1P_CPU) {
        if (g->bot_diff == DIFF_EASY) {
            draw_text_center(42, "BOT EASY MENANG!", COL_GREEN);
        } else if (g->bot_diff == DIFF_NORMAL) {
            draw_text_center(42, "BOT NORMAL MENANG!", COL_P2);
        } else if (g->bot_diff == DIFF_HARD) {
            draw_text_center(42, "BOT HARD MENANG!", COL_MAGENTA);
        } else {
            draw_text_center(42, "BOT GOD MENANG!", COL_RED);
        }
    } else {
        draw_text_center(42, "PEMAIN 2 MENANG!", COL_P2);
    }

    fb_frame(36, 52, 88, 22, COL_WALL);
    if (g->rule == RULE_KOMPETISI) {
        draw_text_center(55, "KOMPETISI", COL_GOLD);
    } else {
        draw_text_center(55, "MODE NORMAL", COL_GREEN);
    }
    fb_number(s1x, 64, g->score1, COL_P1);
    fb_text(77, 64, "-", COL_WHITE);
    fb_number(86, 64, g->score2, COL_P2);

    draw_text_center(78, "KELOMPOK 04", COL_GOLD);
    draw_text_center(89, "ENTER: MAIN LAGI", COL_GREEN);
    draw_text_center(100, "SPACE: KE MENU", COL_WHITE);
}

static void game_draw(const game_t *g) {
    static render_t r = {
        ST_NONE, MODE_1P_CPU, RULE_KOMPETISI,
        -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0
    };

    /* 1. Deteksi perpindahan state */
    if (r.last_state != g->state) {
        if (g->state == ST_MENU) {
            draw_menu_full(g);
            r.last_mode = g->mode;
            r.last_rule = g->rule;
            r.last_bot_diff = g->bot_diff;
            r.last_sens = g->sens_idx;
            r.last_ball_col = g->ball_col_idx;
            r.last_menu_idx = g->menu_idx;
        } else if (g->state == ST_PLAY) {
            draw_play_full(g, &r);
        } else if (g->state == ST_PAUSE) {
            draw_pause_full(g);
            r.last_bot_diff = g->bot_diff;
            r.last_sens = g->sens_idx;
            r.last_ball_col = g->ball_col_idx;
            r.last_pause_idx = g->pause_idx;
        } else if (g->state == ST_GAMEOVER) {
            draw_gameover_full(g);
        }
        r.last_state = g->state;
        return;
    }

    /* 2. Pembaruan parsial saat di Menu */
    if (g->state == ST_MENU) {
        if (r.last_mode != g->mode ||
            r.last_rule != g->rule ||
            r.last_bot_diff != g->bot_diff ||
            r.last_sens != g->sens_idx ||
            r.last_ball_col != g->ball_col_idx ||
            r.last_menu_idx != g->menu_idx) {
            draw_menu_options(g);
            r.last_mode = g->mode;
            r.last_rule = g->rule;
            r.last_bot_diff = g->bot_diff;
            r.last_sens = g->sens_idx;
            r.last_ball_col = g->ball_col_idx;
            r.last_menu_idx = g->menu_idx;
        }
        return;
    }

    /* 3. Pembaruan parsial saat di Pause */
    if (g->state == ST_PAUSE) {
        if (r.last_bot_diff != g->bot_diff ||
            r.last_sens != g->sens_idx ||
            r.last_ball_col != g->ball_col_idx ||
            r.last_pause_idx != g->pause_idx) {
            draw_pause_options(g);
            r.last_bot_diff = g->bot_diff;
            r.last_sens = g->sens_idx;
            r.last_ball_col = g->ball_col_idx;
            r.last_pause_idx = g->pause_idx;
        }
        return;
    }

    /* 4. Pembaruan parsial (anti-flicker) saat Bermain */
    if (g->state == ST_PLAY) {
        int i;
        int is_bot = (g->mode == MODE_1P_CPU);
        int cur_bx = g->bx >> FP_SHIFT;
        int cur_by = g->by >> FP_SHIFT;
        int cur_p1_h = get_p1_height(g);
        int cur_p2_h = get_p2_height(g);
        int p1_wall = (g->p1_wall_timer > 0);
        int p2_wall = (g->p2_wall_timer > 0);
        const ball_pal_t *bp = &BALL_PAL[g->ball_col_idx];

        /* Hapus jejak bola lama */
        for (i = 0; i < r.trail_count; i++) {
            fb_rect(r.trail_x[i], r.trail_y[i], BALL_SZ, BALL_SZ, COL_BG);
        }

        /* Hapus posisi bola lama (termasuk area 1px percikan api) */
        if (r.ball_visible) {
            fb_rect(r.bx, r.by - 1, BALL_SZ, BALL_SZ + 2, COL_BG);
        }

        /* Hapus indikator skill lama jika terlihat */
        if (r.ind_visible) {
            fb_rect(r.ind_x, r.ind_y, IND_SZ, IND_SZ, COL_BG);
            r.ind_visible = 0;
        }

        /* Hapus banner notifikasi skill lama jika terlihat */
        if (r.banner_visible) {
            fb_rect(r.banner_x, r.banner_y, 62, 11, COL_BG);
            r.banner_visible = 0;
        }

        /* Hapus posisi raket lama jika berpindah atau berubah ukuran */
        if (r.p1_y != g->p1_y || r.p1_h != cur_p1_h) {
            fb_rect(P1_X, r.p1_y, PADDLE_W, r.p1_h, COL_BG);
            r.p1_y = g->p1_y;
            r.p1_h = cur_p1_h;
        }
        if (r.p2_y != g->p2_y || r.p2_h != cur_p2_h) {
            fb_rect(P2_X, r.p2_y, PADDLE_W, r.p2_h, COL_BG);
            r.p2_y = g->p2_y;
            r.p2_h = cur_p2_h;
        }

        /* Perbarui tampilan dinding pelindung gawang penuh (Skill WALL) */
        if (p1_wall) {
            uint8_t wc = (g->tick & 4u) ? COL_GOLD : COL_YELLOW;
            fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, wc);
            r.p1_wall_on = 1;
        } else if (r.p1_wall_on) {
            fb_rect(1, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_BG);
            r.p1_wall_on = 0;
        }

        if (p2_wall) {
            uint8_t wc = (g->tick & 4u) ? COL_GOLD : COL_YELLOW;
            fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, wc);
            r.p2_wall_on = 1;
        } else if (r.p2_wall_on) {
            fb_rect(SCREEN_W - 3, ARENA_TOP, 2, ARENA_BOT - ARENA_TOP, COL_BG);
            r.p2_wall_on = 0;
        }

        /* Gambar ulang garis tengah & ornamen oktagon agar selalu utuh */
        draw_court_markings();

        /* Gambar indikator (?) skill di arena jika aktif */
        if (g->ind_active) {
            draw_skill_indicator(g->ind_x, g->ind_y, g->last_hitter, g->tick);
            r.ind_x = g->ind_x;
            r.ind_y = g->ind_y;
            r.ind_visible = 1;
        }

        /* Gambar pop-up notifikasi skill baru jika aktif */
        if (g->skill_banner_timer > 0 && g->skill_banner_id != SKILL_NONE) {
            int bx_ban = (g->skill_banner_who == 1) ? 14 : 84;
            int by_ban = 18;
            draw_skill_banner(bx_ban, by_ban, g->skill_banner_who, g->skill_banner_id);
            r.banner_x = bx_ban;
            r.banner_y = by_ban;
            r.banner_visible = 1;
        }

        /* Gambar ulang kedua raket bergaya 3D bevel */
        draw_paddle_hd(P1_X, g->p1_y, cur_p1_h, 1, 0, 0, g->p1_flash, g->p1_freeze_timer > 0);
        draw_paddle_hd(P2_X, g->p2_y, cur_p2_h, 0, is_bot, g->bot_diff, g->p2_flash, g->p2_freeze_timer > 0);

        /* Gambar jejak bola (api merah-kuning jika Fireball aktif) */
        r.trail_count = 0;
        if (g->serve_timer == 0 && g->trail_len > 0) {
            for (i = g->trail_len - 1; i >= 0; i--) {
                int tx = g->trail_x[i];
                int ty = g->trail_y[i];
                uint8_t tc_mid = g->fire_active ? COL_GOLD : bp->mid;
                uint8_t tc_dim = g->fire_active ? COL_RED  : bp->dim;
                if (i == 0) {
                    fb_rect(tx + 1, ty + 1, 3, 3, tc_mid);
                } else if (i == 1) {
                    fb_rect(tx + 1, ty + 1, 2, 2, tc_dim);
                } else {
                    fb_rect(tx + 1, ty + 1, 1, 1, tc_dim);
                }
                r.trail_x[i] = tx;
                r.trail_y[i] = ty;
            }
            r.trail_count = g->trail_len;
        }

        /* Gambar bola baru */
        draw_ball_hd(cur_bx, cur_by, bp->core,
                     (g->serve_timer > 0 && (g->serve_timer & 8)),
                     g->fire_active, g->tick);
        r.bx = cur_bx;
        r.by = cur_by;
        r.ball_visible = 1;

        /* Perbarui skor HUD hanya saat berubah */
        if (r.last_s1 != g->score1 || r.last_s2 != g->score2 || r.last_target != g->win_target) {
            draw_hud_scores(g);
            r.last_s1 = g->score1;
            r.last_s2 = g->score2;
            r.last_target = g->win_target;
        }

        /* Perbarui tampilan 2 Slot Skill + Ikon Mini hanya saat isi slot berubah */
        if (r.last_p1_s0 != g->p1_slots[0] || r.last_p1_s1 != g->p1_slots[1] ||
            r.last_p2_s0 != g->p2_slots[0] || r.last_p2_s1 != g->p2_slots[1]) {
            draw_skill_slots_hud(g);
            r.last_p1_s0 = g->p1_slots[0];
            r.last_p1_s1 = g->p1_slots[1];
            r.last_p2_s0 = g->p2_slots[0];
            r.last_p2_s1 = g->p2_slots[1];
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