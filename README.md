<div align="center">

# 🏓 [NAMA GAME]

### Game 2D pada Prosesor RISC-V (RV32I) di FPGA Basys 3

![RISC-V](https://img.shields.io/badge/ISA-RISC--V%20RV32I-283272?style=for-the-badge)
![FPGA](https://img.shields.io/badge/FPGA-Basys%203%20(Artix--7)-0A7E8C?style=for-the-badge)
![Vivado](https://img.shields.io/badge/Vivado-[VERSI]-D9534F?style=for-the-badge)
![Clock](https://img.shields.io/badge/Clock-[XX]%20MHz-6C757D?style=for-the-badge)
![Tampilan](https://img.shields.io/badge/VGA-[RESOLUSI]%20%40[XX]%20Hz-2E8B57?style=for-the-badge)

**Proyek Akhir Mata Kuliah Sistem Tertanam**
Program Studi Sarjana Terapan Teknik Elektronika · Fakultas Vokasi · Universitas Negeri Yogyakarta
Semester Gasal 2026/2027

**Kelas C · Kelompok 04**

[🎬 Video Demo]([LINK_VIDEO_YOUTUBE]) · [📊 Laporan Timing](release/timing_summary.txt) · [📈 Utilisasi FPGA](release/utilization.txt)

<br>

<img src="docs/[SCREENSHOT_1].png" width="30%" alt="[Deskripsi 1]">&nbsp;
<img src="docs/[SCREENSHOT_2].png" width="30%" alt="[Deskripsi 2]">&nbsp;
<img src="docs/[SCREENSHOT_3].png" width="30%" alt="[Deskripsi 3]">

</div>

---

## 👥 Anggota Kelompok

| No | Nama | NIM | Peran |
|:--:|---|:--:|---|
| 1 | Aditiya Farel Muhammad | 25090620019 | Pengembang logika game, pengembang hardware RISC-V, demonstran game |
| 2 | Farah Naura Lutfiyani | 25090620021 | Integrator board, penguji selftest dan simulasi prosesor, dokumentator 1 |
| 3 | Denta Hero Pradana | 25090620023 | Pengelola repositori GitHub, pengembang antarmuka, demonstran game |
| 4 | Danang Lutfiyanto | 25090620027 | Penguji demo di laptop dan Basys 3, editor dan pengunggah video ke YouTube |
| 5 | Akbar Angzililminan | 25090620029 | Penguji kontrol keyboard, dokumentator 2, penyusun dan pengunggan laporan |

## 📸 Tampilan

<div align="center">

| [Judul 1] | [Judul 2] |
|:--:|:--:|
| <img src="docs/[file1].png" width="360" alt="[alt]"> | <img src="docs/[file2].png" width="360" alt="[alt]"> |

| [Judul 3] | [Judul 4] |
|:--:|:--:|
| <img src="docs/[file3].png" width="360" alt="[alt]"> | <img src="docs/[file4].png" width="360" alt="[alt]"> |

| [Judul 5] | [Judul 6] |
|:--:|:--:|
| <img src="docs/[file5].png" width="360" alt="[alt]"> | <img src="docs/[file6].png" width="360" alt="[alt]"> |

</div>

## ✨ Fitur

<table>
<tr>
<td width="50%" valign="top">

### Fitur wajib
- Raket kiri digerakkan W/S, raket kanan ↑/↓; keduanya bisa bergerak bersamaan
- Bola memantul di dinding atas/bawah dan di raket
- Poin bertambah saat bola melewati raket lawan
- Pemain pertama yang mencapai 7 poin menang

</td>
<td width="50%" valign="top">

### Pengembangan dan bonus
- Mode 1 pemain melawan komputer (AI sederhana)
- Bola makin cepat setiap kali mengenai raket
- Arah pantulan bergantung pada titik kena di raket
- Garis tengah dan efek visual

</td>
</tr>
</table>

## 🎹 Kontrol

| Layar | Tombol |
|---|---|
| **Menu** | [Tombol] |
| **Bermain (Pemain 1)** | [Tombol] |
| **Bermain (Pemain 2)** | [Tombol] |
| **Jeda** | [Tombol] |
| **Game over** | [Tombol] |
| **Board Basys 3** | [btnU/D/L/R, btnC, SW15, dan lainnya] |

<details>
<summary><b>Alur layar game (state machine)</b></summary>

```mermaid
stateDiagram-v2
    [*] --> [STATE_AWAL]
    [STATE_AWAL] --> [STATE_2]: [pemicu]
    [STATE_2] --> [STATE_3]: [pemicu]
    [STATE_3] --> [STATE_AWAL]: [pemicu]
```

</details>

## 🛠️ Cara Build

Perintah dijalankan dari terminal **[MSYS2 UCRT64 / Linux / lainnya]** di folder kit.

**1. Uji cepat di laptop** (SDL2)
```bash
make pc APP=game
```

**2. Compile untuk RISC-V**
```bash
make rv APP=game CROSS=[AWALAN_COMPILER] MARCH=[rv32i / rv32im]
```

**3. Bitstream di Vivado [VERSI]** (Window → Tcl Console, gunakan `/`)
```tcl
cd [LOKASI_FOLDER]
source hw/vivado/create_project.tcl
source hw/vivado/build_bitstream.tcl
```

**4. Program board:** Hardware Manager → Auto Connect → Program Device → `release/rv32_game.bit`, lalu turunkan **SW15**.

> [Catatan tambahan: batas memori, opsi optimasi, simulasi GHDL, dan lainnya]

## 🧠 Arsitektur SoC

```mermaid
flowchart LR
    CPU["Inti RV32I<br/>[tipe], [XX] MHz"] <--> BUS{{"Bus MMIO"}}
    BUS <--> MEM["Memori utama<br/>[ukuran]"]
    BUS <--> FB["Framebuffer [ukuran]<br/>[format warna]"]
    FB --> VGA["VGA [resolusi] @ [XX] Hz"]
    KB["Keyboard USB<br/>(PS/2 lewat PIC24)"] --> BUS
    BUS --> SEG["7-segment · LED"]
    BUS <--> [PERIFERAL_TUGAS]["[Periferal tugas hardware]<br/>[alamat MMIO]"]
    BUS <--> MISC["FRAME · RAND · BTN · SW"]
```

## ⚙️ Tugas Hardware

### 1. [Nama tugas hardware pertama, misalnya Timer MMIO]

[Deskripsi singkat: fungsi, resolusi, alamat register, cara baca/tulis.]

| Berkas | Fungsi |
|---|---|
| `[path/berkas1]` | [Fungsi] |
| `[path/berkas2]` | [Fungsi] |
| `[path/testbench]` | [Apa yang diuji] |
| `[path/kode_sw]` | [Fungsi] |

### 2. [Nama tugas hardware kedua, misalnya Ekstensi M]

[Deskripsi singkat: instruksi yang didukung, jumlah siklus, perilaku khusus.]

| Berkas | Fungsi |
|---|---|
| `[path/berkas1]` | [Fungsi] |
| `[path/berkas2]` | [Fungsi] |
| `[path/testbench]` | [Apa yang diuji] |

### Hasil pengujian

| Pengujian | Harapan | Simulasi | Board |
|---|--:|--:|--:|
| [Pengujian 1] | [nilai] | [nilai] | [nilai] |
| [Pengujian 2] | [nilai] | [nilai] | [nilai] |
| [Pengujian 3] | [nilai] | [nilai] | [nilai] |

### Perbandingan kinerja

| Potongan | Tanpa [fitur] | Dengan [fitur] | Percepatan |
|---|--:|--:|--:|
| [Potongan 1] | [µs] | [µs] | [×] |
| [Potongan 2] | [µs] | [µs] | [×] |
| [Potongan 3] | [µs] | [µs] | [×] |

> [Catatan: kondisi pengukuran, apa yang belum diukur, dan keterbatasan.]

## 📊 Sumber Daya FPGA

Dari `release/utilization.txt` dan `release/timing_summary.txt` (xc7a35tcpg236-1):

| Sumber daya | Terpakai | Tersedia | Persentase |
|---|--:|--:|--:|
| Slice LUT | [nilai] | 20.800 | [%] |
| Slice Register (FF) | [nilai] | 41.600 | [%] |
| Block RAM Tile | [nilai] | 50 | [%] |
| DSP | [nilai] | 90 | [%] |
| **WNS** | **[nilai] ns** | | [status timing di XX MHz] |

| Sumber daya | [Konfigurasi A, misalnya ENABLE_M = false] | [Konfigurasi B, misalnya ENABLE_M = true] |
|---|--:|--:|
| Slice LUT | [nilai] | [nilai] |
| Slice Register | [nilai] | [nilai] |
| DSP | [nilai] | [nilai] |
| WNS (ns) | [nilai] | [nilai] |

## 🧪 Cara Pengujian

```bash
python3 hw/sim/check_model.py     # [keterangan]
make test-hw                      # [keterangan]
make rv APP=selftest MARCH=[...]  # [keterangan]
make rv APP=bench_m MARCH=[...]   # [keterangan]
```

[Langkah pengujian di board dan hasil yang diharapkan.]

## 🩹 Catatan Perbaikan dan Masalah yang Ditemui

| Masalah | Penyebab | Penyelesaian |
|---|---|---|
| [Gejala masalah 1] | [Penyebab, tandai bila masih dugaan] | [Solusi] |
| [Gejala masalah 2] | [Penyebab] | [Solusi] |

## 📁 Struktur Repositori

```
hw/          [isi folder hw]
sw/game/     [isi folder game]
sw/common/   [isi folder common]
sw/[app_lain]/   [keterangan]
release/     [isi folder release]
docs/        [isi folder docs]
```

## 🤖 Pengungkapan Penggunaan AI dan Sumber

- Kode awal: **RV32 Game Kit** dari dosen pengampu (Faris Yusuf Baktiar, M.Cs.).
- Alat bantu AI yang dipakai kelompok:

| Alat bantu AI | Dipakai untuk |
|---|---|
| **[Nama AI dan versi]** | [Bagian yang dibantu, misalnya file / fitur tertentu] |
| **[Nama AI dan versi]** | [Bagian yang dibantu] |

- [Pernyataan bahwa keluaran AI dijalankan dan diuji oleh kelompok, di laptop dan di board.]
- [Pernyataan sumber kode / aset lain, bila ada.]

---

<div align="center">

Dibuat untuk Mata Kuliah **Sistem Tertanam** · Prodi D4 Teknik Elektronika · FV UNY

</div>
