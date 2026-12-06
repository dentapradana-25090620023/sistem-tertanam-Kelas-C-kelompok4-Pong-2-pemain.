/*
 * bench_m.c -- Pengukuran ekstensi M dengan timer MMIO (tugas hardware RISC-V)
 *
 * Mengukur waktu (mikrodetik) untuk empat potongan program (masing-masing
 * N iterasi): loop kosong, perkalian, pembagian, sisa bagi. Hasil ditampilkan
 * di layar VGA dan 7-segment. Juga memeriksa kebenaran hasil mul/div/rem
 * terhadap perhitungan geser-tambah di software (pembanding yang tidak memakai
 * instruksi M).
 *
 * Cara pakai (dua kali, lalu bandingkan angkanya untuk laporan):
 *   make rv APP=bench_m                  -> tanpa ekstensi M (software __mulsi3, ...)
 *   [Generate Bitstream, Program Device, catat angka di layar]
 *   make rv APP=bench_m MARCH=rv32im     -> dengan ekstensi M (instruksi mul/div)
 *   [Generate Bitstream, Program Device, catat angka di layar]
 *
 * Register timer (hw/periph/timer_mmio.vhd):
 *   0x2000_0020  baca = penghitung mikrodetik (1 hitungan = 25 siklus clock)
 *   0x2000_0024  kontrol: bit 0 = enable, bit 1 = clear (tulis 3 = nolkan + jalan)
 * Di laptop (make pc APP=bench_m) timer diganti penghitung palsu agar program
 * tetap bisa dicoba; angka waktu di laptop tidak bermakna.
 */
#include "hal.h"

#ifdef __riscv
#define TMR_US   (*(volatile uint32_t *)0x20000020u)
#define TMR_CTRL (*(volatile uint32_t *)0x20000024u)
#else
static volatile uint32_t fake_us, fake_ctrl;
#define TMR_US   fake_us
#define TMR_CTRL fake_ctrl
#endif
#define TMR_START()  (TMR_CTRL = 3u)        /* clear + enable */

#define N       256          /* iterasi per pengukuran (pangkat 2, jadi >> 8 = / 256) */
#define N_SHIFT 8

static volatile uint32_t va = 123457u;
static volatile uint32_t vb = 789u;
static volatile int32_t  sa = -123457;
static volatile int32_t  sb = 789;
static volatile uint32_t sink;

/* ---- Pembanding tanpa instruksi M dan tanpa operator * / % ------------------- */
static uint32_t ref_mul(uint32_t a, uint32_t b)
{
    uint32_t r = 0;
    while (b) {
        if (b & 1) r += a;
        a <<= 1;
        b >>= 1;
    }
    return r;
}

static uint32_t ref_divmod(uint32_t n, uint32_t d, uint32_t *rem)
{
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    *rem = r;
    return q;
}

static uint32_t uabs(int32_t v) { return v < 0 ? 0u - (uint32_t)v : (uint32_t)v; }

/* ---- Hasil pengukuran ---------------------------------------------------------- */
typedef struct { uint32_t us; } meas_t;

static void show_row(int y, const char *name, meas_t m)
{
    fb_text(4, y, name, COLOR_YELLOW);
    fb_number(40, y, (int)m.us, COLOR_WHITE);                        /* total mikrodetik */
    fb_number(100, y, (int)((m.us * 1000u) >> N_SHIFT), COLOR_GREEN); /* nanodetik per iterasi */
}

int main(void)
{
    meas_t m_base, m_mul, m_div, m_rem;
    uint32_t i, x, y;
    int ok_mul = 1, ok_div = 1, ok_rem = 1;

    hal_init();
    fb_clear(COLOR_BLACK);
    fb_text(4, 4, "BENCH EKSTENSI M", COLOR_WHITE);
    fb_text(4, 14, "N=256 ITERASI", COLOR_GRAY);

    /* 1. loop kosong (pembanding: biaya loop dan akses memori saja) */
    TMR_START();
    for (i = 0; i < N; i++) {
        x = va + i; y = vb + (i & 7);
        sink = x + y;
    }
    m_base.us = TMR_US;

    /* 2. perkalian */
    TMR_START();
    for (i = 0; i < N; i++) {
        x = va + i; y = vb + (i & 7);
        sink = x * y;
    }
    m_mul.us = TMR_US;

    /* 3. pembagian bertanda (div) */
    TMR_START();
    for (i = 0; i < N; i++) {
        int32_t p = sa - (int32_t)i, q = sb + (int32_t)(i & 7);
        sink = (uint32_t)(p / q);
    }
    m_div.us = TMR_US;

    /* 4. sisa bagi bertanda (rem) */
    TMR_START();
    for (i = 0; i < N; i++) {
        int32_t p = sa - (int32_t)i, q = sb + (int32_t)(i & 7);
        sink = (uint32_t)(p % q);
    }
    m_rem.us = TMR_US;

    /* ---- pemeriksaan kebenaran (di luar jendela pengukuran) ---- */
    for (i = 0; i < N; i++) {
        uint32_t r, ux = va + i, uy = vb + (i & 7);
        int32_t  p = sa - (int32_t)i, q = sb + (int32_t)(i & 7);
        uint32_t uq, ur, mag_q, mag_r;

        if (ux * uy != ref_mul(ux, uy)) ok_mul = 0;

        uq = ref_divmod(ux, uy, &ur);                       /* tak bertanda */
        if (ux / uy != uq || ux % uy != ur) ok_div = 0;

        mag_q = ref_divmod(uabs(p), uabs(q), &mag_r);       /* bertanda */
        r = (p < 0) != (q < 0) ? 0u - mag_q : mag_q;
        if ((uint32_t)(p / q) != r) ok_div = 0;
        r = p < 0 ? 0u - mag_r : mag_r;
        if ((uint32_t)(p % q) != r) ok_rem = 0;
    }

    /* ---- tampilan ---- */
    fb_text(4, 28, "BARIS", COLOR_GRAY);
    fb_text(40, 28, "US TOTAL", COLOR_GRAY);
    fb_text(100, 28, "NS/ITER", COLOR_GRAY);
    show_row(38, "KOSONG", m_base);
    show_row(48, "MUL", m_mul);
    show_row(58, "DIV", m_div);
    show_row(68, "REM", m_rem);

    fb_text(4, 84, "HASIL MUL", COLOR_WHITE); fb_text(60, 84, ok_mul ? "OK" : "SALAH", ok_mul ? COLOR_GREEN : COLOR_RED);
    fb_text(4, 94, "HASIL DIV", COLOR_WHITE); fb_text(60, 94, ok_div ? "OK" : "SALAH", ok_div ? COLOR_GREEN : COLOR_RED);
    fb_text(4, 104, "HASIL REM", COLOR_WHITE); fb_text(60, 104, ok_rem ? "OK" : "SALAH", ok_rem ? COLOR_GREEN : COLOR_RED);

    seg7_hex((uint16_t)((m_mul.us * 1000u) >> N_SHIFT));   /* ns per iterasi perkalian */
    led_set((ok_mul && ok_div && ok_rem) ? 0x0001 : 0x0000);

    for (;;)
        wait_vsync();
    return 0;
}
