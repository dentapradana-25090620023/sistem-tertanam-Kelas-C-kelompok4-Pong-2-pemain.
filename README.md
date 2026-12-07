<div align="center">

# 🏓 Pong 🏓 

### Game 2D pada Prosesor RISC-V (RV32I) di FPGA Basys 3

**Proyek Akhir Mata Kuliah Sistem Tertanam**
Program Studi Sarjana Terapan Teknik Elektronika · Fakultas Vokasi · Universitas Negeri Yogyakarta
Semester Gasal 2026/2027

**Kelas C · Kelompok 04**

[[🎥 Video Demo](https://youtu.be/EYW97UfPzHg) · [📊 Laporan Timing](release/timing_summary.txt) · [📈 Utilisasi FPGA](release/utilization.txt) ·

<br>

<img src="docs/pong_menu.png" width="30%" alt="Menu utama">&nbsp;
<img src="docs/pong_arcade.png" width="30%" alt="Bermain">&nbsp;
<img src="docs/pong_gameover.png" width="30%" alt="Game over">

</div>

---

## 👥 Anggota Kelompok

| No | Nama | NIM | Peran |
|:--:|---|:--:|---|
| 1 | Aditiya Farel Muhammad | 25090620019 | Pengembang logika game, pengembang hardware RISC-V, demonstran game |
| 2 | Farah Naura Lutfiani | 25090620021 | Penguji demo di laptop dan Basys 3, penguji selftest dan simulasi prosesor, dokumentator 1 |
| 3 | Denta Hero Pradana | 25090620023 |  Pengelola repositori GitHub, pengembang antarmuka, demonstran game |
| 4 | Danang Lutviyanto | 25090620027 | Integrator board, editor dan pengunggah video ke YouTube |
| 5 | Akbar Angzililminan | 25090620029 | Penguji kontrol keyboard, dokumentator 2, penyusun dan pengunggan laporan |

## 📸 Tampilan

<div align="center">

| Menu utama | Pengaturan skin tongkat dan bola |
|:--:|:--:|
| <img src="docs/pong_menu.png" width="360" alt="Menu utama"> | <img src="docs/pong_skin.png" width="360" alt="Pengaturan skin"> |

| Mode Arcade | Mode 2 pemain |
|:--:|:--:|
| <img src="docs/pong_arcade.png" width="360" alt="Mode Arcade"> | <img src="docs/pong_2p.png" width="360" alt="Mode 2 pemain"> |

| Skill aktif (Arcade) | Boss GOD |
|:--:|:--:|
| <img src="docs/pong_skill.png" width="360" alt="Skill aktif"> | <img src="docs/pong_boss.png" width="360" alt="Boss GOD"> |

| Pause | Game over |
|:--:|:--:|
| <img src="docs/pong_pause.png" width="360" alt="Pause"> | <img src="docs/pong_gameover.png" width="360" alt="Game over"> |

| Kredit tim pengembang |
|:--:|
| <img src="docs/pong_kredit.png" width="360" alt="Kredit"> |

</div>

## ✨ Fitur

<table>
<tr>
<td width="50%" valign="top">

### Fitur wajib
- 🎮 Raket kiri digerakkan W/S, raket kanan ↑/↓; keduanya bisa bergerak bersamaan
- 🧱 Bola memantul di dinding atas/bawah dan di raket
- 🔢 Poin bertambah saat bola melewati raket lawan
- 🏆 Pemain pertama yang mencapai 7 poin menang

</td>
<td width="50%" valign="top">

### Bonus dan pengembangan
- 🤖 Mode 1 pemain melawan melawan komputer/AI sederhana (EASY sampai GOD)
- 🚀 Bola makin cepat setiap kali mengenai raket
- 📐 Arah pantulan bergantung pada titik kena di raket
- ✨ Garis tengah, jejak bola, kilatan raket
- 🔢 Posisi dan kecepatan bola **fixed-point** (posisi ×16)
- 🕹️ Mode **ARCADE** 4 stage, boss GOD (Amaterasu)
- 💥 6 skill: Api, Gawang, Besar, Beku, Kecil, Zigzag (2 slot per pemain)
- 🎨 Kostum raket (huruf dan simbol), 7 skin bola, pilihan warna
- ⏸️ Pause, layar kredit, 4 tingkat kecepatan raket

</td>
</tr>
</table>


## 🎹 Kontrol

| Layar | Tombol |
|---|---|
| **Menu** | `↑/↓` atau `W/S` pilih · `←/→` atau `A/D` ubah nilai · `Enter` konfirmasi · `Space` mulai |
| **Bermain (2P)** | P1 = `W/S` gerak, `A/D` skill · P2 = `↑/↓` gerak, `←/→` skill · `P` atau `Enter` jeda |
| **Bermain (1P BOT)** | Kontrol sisi yang dipilih (KIRI atau KANAN), bot menggerakkan sisi lawan |
| **Pause** | `↑/↓` pilih · `←/→` ubah · `Enter` konfirmasi · `P` lanjut · `Space` ke menu |
| **Game over** | `Enter` main lagi · `Space` ke menu |
| **Stage clear** | `Enter` lanjut stage · `Space` ke menu |
| **Board Basys 3** | `btnU/D/L/R` = panah · `btnC` = Enter/Space · `SW0` = tampilkan waktu `game_update` di 7-segment |

Untuk aturan sesuai spesifikasi G.1 (7 poin), pilih mode **2P VS** dan rule **NORMAL** di menu.

<details>
<summary><b>Alur layar game (state machine)</b></summary>

```mermaid
stateDiagram-v2
    [*] --> MENU
    MENU --> PLAY: MULAI / Space
    MENU --> SKIN: GANTI SKIN
    SKIN --> MENU: SIMPAN / Space
    MENU --> CREDITS: TIM / KREDIT
    CREDITS --> MENU: Enter / Space
    PLAY --> PAUSE: P / Enter
    PAUSE --> PLAY: LANJUT / P
    PAUSE --> MENU: KE MENU UTAMA
    PLAY --> STAGE_CLEAR: menang stage (Arcade)
    STAGE_CLEAR --> PLAY: Enter
    STAGE_CLEAR --> MENU: Space
    PLAY --> GAMEOVER: poin target tercapai
    GAMEOVER --> PLAY: Enter
    GAMEOVER --> MENU: Space
```

</details>

## 🛠️ Cara Build

Perintah dijalankan dari terminal **MSYS2 UCRT64** (Windows) di folder proyek (tempat `Makefile` berada).

```bash
cd /c/Proyek/rv32-game-kit
```

**1. Uji cepat di laptop**
```bash
make pc APP=game
```

**2. Simulasi GHDL (opsional)**
```bash
make sim APP=game FRAMES=2        # hasil: build/frame.png
```

**3. Compile untuk RISC-V**
```bash
make rv APP=game
```

**4. Bitstream di Vivado 2026.1**

1. Buka `build/vivado/rv32_game_kit.xpr`.
2. Klik kanan **synth_1**, pilih **Reset Runs**, lalu **Generate Bitstream**.
3. **Hardware Manager → Auto Connect → Program Device** dengan `top_basys3.bit`, lalu tekan tombol reset CPU.

> Jika synthesis gagal karena `timer_mmio` tidak ditemukan, tambahkan `hw/periph/timer_mmio.vhd` lewat **Add Sources** (tanpa mencentang "Copy sources into project").

## 🧠 Arsitektur SoC

```mermaid
flowchart LR
    CPU["Inti RV32I<br/>multi-cycle, 25 MHz"] <--> BUS{{"Bus MMIO"}}
    BUS <--> MEM["Memori utama<br/>32 KB"]
    BUS <--> FB["Framebuffer 160×120<br/>RGB332"]
    FB --> VGA["VGA 640×480 @ 60 Hz"]
    KB["Keyboard USB (PS/2)"] --> BUS
    BUS --> SEG["7-segment · LED"]
    BUS <--> TIM["Timer MMIO<br/>0x2000_0020"]
```

## ⏲️ Tugas Hardware (Langkah 7)

Tugas yang dikerjakan: **Ekstensi M (RV32M)**, yaitu perkalian dan pembagian di hardware.

| Berkas | Perubahan |
|---|---|
| `hw/core/rv_pkg.vhd` | Konstanta operasi ALU untuk instruksi M dan `F7_MULDIV` (`funct7 = 0000001`) |
| `hw/core/alu.vhd` | Operasi `mul`, `mulh`, `mulhsu`, `mulhu` |
| `hw/core/rv32i_core.vhd` | Decoder instruksi M, keadaan `S_DIV` pada mesin keadaan (pembagi iteratif), dan generic `ENABLE_M` |
| `hw/sim/tb_rv32m.vhd` | Testbench instruksi M dan kasus khusus |
 
| Instruksi | Implementasi | Siklus |
|---|---|--:|
| `mul`, `mulh`, `mulhsu`, `mulhu` | Dihitung di ALU | 2 |
| `div`, `divu`, `rem`, `remu` | Pembagi iteratif (keadaan `S_DIV`) | 35 |
 
Kasus khusus sesuai spesifikasi RISC-V: pembagi nol menghasilkan hasil bagi `0xFFFFFFFF` dan sisa sama dengan yang dibagi, sedangkan overflow bertanda (`-2^31 ÷ -1`) menghasilkan `-2^31` dengan sisa 0.
 
Generic `ENABLE_M` bernilai `false` mengembalikan inti menjadi RV32I murni (instruksi M dianggap tak dikenal dan prosesor berhenti). `MARCH=rv32i` pada `make rv` hanya membatasi instruksi yang dihasilkan compiler. Program dikompilasi dengan `make rv APP=<nama> MARCH=rv32im`.

### Pengujian

`make sim-m` mengompilasi `rv_pkg`, `alu`, `regfile`, `rv32i_core`, dan testbench `tb_rv32m` dengan GHDL, lalu menjalankannya. Testbench memeriksa instruksi M dan kasus khusus (pembagian nol, overflow bertanda). Hasilnya `PASS: RV32M instructions and corner cases passed`. Empat peringatan `metavalue detected` pada waktu 0 muncul karena sinyal belum terinisialisasi sebelum reset dan tidak memengaruhi hasil.

**Selftest lulus.** Build `make rv APP=selftest MARCH=rv32im` dijalankan di Basys 3. Instruksi `mul`, `div`, `rem`, dan `divu` terpakai asli (terlihat di `build/selftest.lst`). Semua 15 kelompok instruksi OK dan layar menampilkan **SEMUA LULUS**.
<img src="docs/selftest.png" width="360" alt="Hasil Selftest">

### Jumlah siklus satu frame, sebelum dan sesudah

Diukur dengan timer MMIO di alamat `0x20000020` (`ENABLE_HW_TIMER` aktif di `game.c`). Nilainya tampil di 7-segment saat `SW0` dinyalakan. Timer menghitung **mikrodetik**, sehingga 1 µs ≈ 25 siklus pada clock 25 MHz. Yang diukur adalah waktu kerja aktif untuk input, update, dan gambar, **tidak termasuk** waktu menunggu VSync. Satu frame VGA (800 × 525 pada 25 MHz) ≈ 420.000 siklus ≈ 16.800 µs.

Program yang diukur: **game** (`APP=game`). Pengukuran "sebelum" memakai program yang dikompilasi tanpa instruksi M (perkalian dan pembagian lewat fungsi software), dijalankan pada hardware yang sama.

| Build | Perintah | 7-segment (hex) | Durasi (µs) | Siklus | % frame |
|---|---|:--:|--:|--:|--:|
| RV32I (sebelum) | `make rv APP=game MARCH=rv32i` | 02F1 | 753 | 18.825 | 4,5% |
| RV32IM (sesudah) | `make rv APP=game MARCH=rv32im` | 02CC | 716 | 17.900 | 4,3% |

Percepatannya 753 ÷ 716 = 1,05 kali.
Dampaknya kecil karena kedua build hanya memakai sekitar 4,3–4,5% dari periode frame dan game ini jarang melakukan perkalian dan pembagian.

## 📁 Struktur Repositori

```
hw/              VHDL: inti RV32I, memori, periferal, SoC, testbench, skrip Vivado
sw/game/         game.c (Pong Pixel Retro-HD)
sw/common/       HAL, font, gfx, libmini
tools/           skrip bantu (bin2vhd.py, ppm2png.py)
release/         bitstream, utilization.txt, timing_summary.txt
docs/            screenshot game
```

## 🤖 Penggunaan AI dan Sumber

- Kode awal: **RV32 Game Kit** dari dosen pengampu.
- Tidak ada kode yang disalin dari kelompok lain.
- Alat bantu AI yang dipakai kelompok:

| Alat bantu AI | Dipakai untuk |
|---|---|
| Claude Sonnet 5.5 (Anthropic), tingkat Mediumv | Memandu langkah kerja proyek (instalasi MSYS2 UCRT64, make, dan pustaka SDL2; penyiapan compiler RISC-V; repositori; Vivado; bitstream; pemrograman Basys 3) |
| Copilot | Membantu proses pengembangan dan pengujian game FPGA, termasuk perbaikan antarmuka navigasi, debugging input keyboard, penyelesaian masalah build dan konfigurasi toolchain, deployment ke board Basys 3, serta pengelolaan kode sumber menggunakan GitHub. |
| ChatGPT | Digunakan sebagai sarana pendukung dalam proses perancangan, pengembangan, pengujian, dan dokumentasi sistem. Pemanfaatannya mencakup pemberian referensi teknis terkait pemrograman VHDL, analisis dan penyelesaian kesalahan (debugging), pendampingan dalam penggunaan perangkat lunak Vivado, serta interpretasi hasil sintesis, analisis timing, dan utilisasi FPGA dan membantu pengelolaan repository GitHub, termasuk pengelolaan branch, commit, dan push, serta penyusunan dokumentasi teknis proyek. |

---

<div align="center">

Dibuat untuk Mata Kuliah **Sistem Tertanam** · Prodi D4 Teknik Elektronika · FV UNY

</div>
