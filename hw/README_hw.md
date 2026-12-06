# Catatan Hardware — Timer MMIO dan Ekstensi M

Kit awal sudah berisi SoC lengkap (inti RV32I, memori, VGA, PS/2, 7-segment, skrip Vivado).
Tugas hardware kelompok (Langkah 7 jobsheet) dikerjakan dua buah, masing-masing dengan testbench.

| Tugas | Isi | Bukti untuk laporan |
| --- | --- | --- |
| **Timer MMIO** | penghitung mikrodetik di `0x2000_0020`, kontrol di `0x2000_0024` | `tb_timer`, tabel pengukuran |
| **Ekstensi M** | `mul mulh mulhsu mulhu div divu rem remu` | `tb_alu_m`, `tb_divider`, `tb_core_m`, selftest `rv32im`, waktu sebelum dan sesudah |

## 1. File

| File | Status | Keterangan |
| --- | --- | --- |
| `hw/periph/timer_mmio.vhd`, `hw/sim/tb_timer.vhd` | milik kelompok | timer 1 MHz (25 MHz ÷ 25). Satu perbaikan kecil di `tb_timer`: `wait for 1 ns` sebelum `assert` tahap clear |
| `hw/top/soc.vhd` | timer milik kelompok, **ditambah** generic `ENABLE_M` | bagian timer tidak diubah |
| `hw/core/rv_pkg.vhd` | diubah | konstanta `ALU_MUL/MULH/MULHSU/MULHU`, `F7_MULDIV` |
| `hw/core/alu.vhd` | `mul` milik kelompok, **dilengkapi** | satu pengali 33×33 bit untuk keempat varian perkalian |
| `hw/core/divider.vhd` | **baru** | pembagi restoring 32 siklus, pembagi nol dan overflow sesuai spesifikasi |
| `hw/core/rv32i_core.vhd` | diubah | generic `ENABLE_M`, deteksi funct7 = 0000001, keadaan `S_DIV` |
| `hw/sim/tb_alu_m, tb_divider, tb_core_m, tb_util_pkg` | **baru** | testbench self-checking |
| `hw/sim/gen_m_vectors.py`, `check_model.py` | **baru** | pembangkit data uji (referensi Python) dan model algoritma |
| `hw/sim/m_vectors_pkg.vhd`, `core_m_prog_pkg.vhd` | dibangkitkan otomatis | jangan disunting manual |
| `hw/sim/run_tests.sh`, `Makefile`, `hw/vivado/create_project.tcl` | diubah | `make test-hw`; file baru masuk daftar sumber GHDL dan fileset simulasi Vivado |
| `sw/bench_m/bench_m.c` | **baru** | pengukur waktu mul/div/rem di board |

`sw/game/game.c` dan `hw/mem/program_init.vhd` **tidak diubah**.

## 2. Rancangan ekstensi M

Opcode `0110011`, `funct7 = 0000001`:

| funct3 | Instruksi | Dikerjakan oleh | Siklus |
| --- | --- | --- | --- |
| 000 | `mul` (32 bit rendah) | ALU | 2 |
| 001 | `mulh` (tinggi, signed×signed) | ALU | 2 |
| 010 | `mulhsu` (tinggi, signed×unsigned) | ALU | 2 |
| 011 | `mulhu` (tinggi, unsigned×unsigned) | ALU | 2 |
| 100 | `div` | `divider.vhd` | 35 |
| 101 | `divu` | `divider.vhd` | 35 |
| 110 | `rem` | `divider.vhd` | 35 |
| 111 | `remu` | `divider.vhd` | 35 |

- Pembagi nol: `div/divu` = `0xFFFFFFFF`, `rem/remu` = yang dibagi. `-2^31 / -1`: `div` = `0x80000000`, `rem` = 0.
- Generic `ENABLE_M` di `soc.vhd` (bawaan `true`). Bila `false`, instruksi M dianggap tak dikenal (LED15 menyala).
  Dipakai untuk membandingkan sumber daya sebelum dan sesudah ekstensi M.

## 3. Cara menguji

```bash
python3 hw/sim/check_model.py     # tanpa simulator: algoritma ALU dan divider vs spesifikasi RV32M
make test-hw                      # GHDL: tb_alu_m, tb_divider, tb_timer, tb_core_m (M aktif dan nonaktif)
```
Di Vivado: `source hw/vivado/create_project.tcl`, lalu `set_property top tb_core_m [get_filesets sim_1]` dan
`launch_simulation` (ulangi untuk `tb_alu_m`, `tb_divider`, `tb_timer`).

Di board:
1. `make rv APP=selftest MARCH=rv32im` → Generate Bitstream → Program Device. Selftest harus lulus seperti di laptop.
2. Pengukuran (dua kali) lalu foto layar:
   ```bash
   make rv APP=bench_m                  # tanpa M (software __mulsi3, __divsi3)
   make rv APP=bench_m MARCH=rv32im     # dengan M
   ```
   Layar: `US TOTAL` dan `NS/ITER` untuk loop kosong, MUL, DIV, REM, serta `OK/SALAH` untuk kebenaran hasil.
3. Game memakai timer bila `#define ENABLE_HW_TIMER 0` diubah menjadi `1` di `game.c`; sakelar **SW0 = 1** lalu
   menampilkan waktu `game_update` di 7-segment. Setelah mengubahnya, jalankan `make rv APP=game` dan commit
   `program_init.vhd` **oleh satu orang saja** (file ini dibangkitkan otomatis; jangan di-*merge* manual).

## 4. Tabel untuk laporan

| Potongan (N = 256) | µs tanpa M | µs dengan M | Percepatan |
| --- | --- | --- | --- |
| Loop kosong | | | |
| MUL | | | |
| DIV | | | |
| REM | | | |
| `game_update` satu frame | | | |

| Sumber daya | ENABLE_M = false | ENABLE_M = true |
| --- | --- | --- |
| Slice LUT | | |
| Slice Register | | |
| DSP | | |
| WNS (ns) | | |

Isi dari `release/utilization.txt` dan `release/timing_summary.txt`. Untuk kolom "false": ubah
`ENABLE_M : boolean := true` di `soc.vhd` menjadi `false`, jalankan `build_bitstream.tcl`, simpan laporannya,
lalu kembalikan ke `true`.

## 5. Yang belum diverifikasi (jujur)
- VHDL ini **belum pernah dikompilasi atau disimulasikan** (pembuatnya tidak punya GHDL maupun Vivado). Yang sudah
  dicek: algoritma lewat model Python (2.048 vektor + 20.000 acak benar), isi program mesin untuk `tb_core_m`,
  dan struktur blok VHDL. Jalankan `make test-hw` dan Vivado; bila ada error kompilasi, catat pesannya persis.
- Jumlah DSP, LUT, dan WNS pada 25 MHz baru diketahui setelah sintesis. Perkalian sengaja kombinasional.
- `release/` (bitstream dan laporan Vivado) hanya bisa dibuat di komputer yang ada Vivado: `source hw/vivado/build_bitstream.tcl`.

## 6. Pertanyaan untuk dipahami sebelum presentasi
1. Mengapa `mul` cukup 2 siklus tetapi `div` butuh 35? Apa yang berbeda dari sisi rangkaian?
2. Mengapa hasil `div` ditulis ke register pada `S_DIV`, bukan `S_EXEC`?
3. Pengali dibuat 33 bit, bukan 32. Apa yang salah pada `mulhu` bila memakai pengali 32 bit bertanda? Coba `0xFFFFFFFF × 0xFFFFFFFF`.
4. Mengapa `-2^31 / -1` tidak butuh kode khusus di `divider.vhd`, sedangkan pembagi nol butuh?
5. Timer berresolusi 1 µs = 25 siklus clock. Apa batasnya untuk mengukur satu instruksi `mul` (2 siklus)? Bagaimana
   `bench_m` mengatasinya?
