<div align="center">

# 🚀 Space Shooter — RISC-V RV32IM FPGA Console

**Konsol Game 2D Berbasis Prosesor Multi-Cycle RISC-V 32-Bit (RV32IM) pada Digilent Basys 3**

[![Architecture](https://img.shields.io/badge/ISA-RISC--V%20RV32IM-00599C?style=for-the-badge&logo=riscv&logoColor=white)](https://riscv.org/)
[![FPGA](https://img.shields.io/badge/FPGA-Digilent%20Basys%203-E31937?style=for-the-badge&logo=amd&logoColor=white)](https://digilent.com/reference/programmable-logic/basys-3/start)
[![HDL](https://img.shields.io/badge/HDL-VHDL-4B8BBE?style=for-the-badge)](https://github.com/Rifzkhy/sistem-tertanam-d2-kel03-shooter)
[![Timing](https://img.shields.io/badge/Timing%2025MHz-WNS%20%2B15.085ns-2EA44F?style=for-the-badge)](release/timing_summary.txt)

[🎬 Tonton Video Demo](https://youtu.be/A-50Lnmej7E) • [📦 Unduh Bitstream](release/rv32_game.bit) • [📊 Laporan Timing](release/timing_summary.txt)

</div>

---

## 📌 Deskripsi Proyek

Proyek akhir mata kuliah **Sistem Tertanam** (D4 Teknik Elektronika — Fakultas Vokasi, Universitas Negeri Yogyakarta). Sistem ini mengimplementasikan inti prosesor **RISC-V RV32IM** *multi-cycle* yang diperluas dengan unit aritmatika perkalian dan pembagian perangkat keras untuk menjalankan permainan **Penembak Luar Angkasa Mini (*Space Shooter*)** secara *bare-metal* pada papan FPGA **Digilent Basys 3**.

---

## 👥 Tim Pengembang — Kelompok 03 (Kelas D2)

| No | Nama Mahasiswa | NIM | Peran Utama |
| :-: | :--- | :---: | :--- |
| 1 | **Murniati** | `25090620052` | Dokumentasi, Analisis Lintas ISA & Laporan Akhir |
| 2 | **Muhammad Rifzkhy All Fhayed** | `25090620055` | Arsitektur Hardware RV32IM, Sintesis Vivado & Game Engine |
| 3 | **Nafys Mawlana Rahman** | `25090620056` | Pengujian Perangkat Keras Basys 3 & Verifikasi Sistem |
| 4 | **Bayu Aji Wibowo** | `25090620058` | Pengujian Fungsional, Simulasi & Dokumentasi Pengujian |

---

## 🎮 Fitur Permainan & Kontrol

Permainan berjalan sinkron pada **60 FPS** (`wait_vsync`) dengan ukuran biner statis **6.592 byte** (~17% dari kapasitas 32 KB memori utama) tanpa alokasi memori dinamis.

### Kontrol Keyboard USB HID
| Tombol | Fungsi |
| :---: | :--- |
| <kbd>A</kbd> / <kbd>D</kbd> atau <kbd>←</kbd> / <kbd>→</kbd> | Menggerakkan pesawat pemain ke kiri / kanan |
| <kbd>Space</kbd> | Menembakkan peluru (maksimal 3 peluru aktif bersamaan) |
| <kbd>P</kbd> | Jeda (*Pause*) / lanjutkan permainan |
| <kbd>Enter</kbd> | Memulai permainan atau mengulang setelah *Game Over* |

### Mekanika Utama
* **4 State Machine:** `ST_MENU` (layar judul & panduan), `ST_PLAY` (arena aktif), `ST_PAUSE` (jeda tanpa menghapus arena), dan `ST_GAMEOVER` (`MENANG!` / `KALAH!` dengan *restart* instan tanpa reset board).
* **3 Gelombang (*Wave*) Musuh:** Formasi `3 × 8` (24 musuh) dengan 3 desain *sprite* dan warna berbeda tiap baris, disertai peningkatan kecepatan gerak dan agresivitas tembakan di setiap *wave*.
* **Tembakan Acak & Anti-Flicker:** Musuh menembak balik secara acak berbasis LFSR (`rand16()`), sementara *rendering* hanya memperbarui koordinat piksel objek yang berpindah tanpa memanggil `fb_clear()` di dalam *loop* utama.
* **Sinkronisasi Periferal Board:** Skor dan sisa nyawa ditampilkan secara *real-time* pada HUD layar VGA, **7-segment display**, serta indikator **LED** board Basys 3.

---

## ⚙️ Arsitektur Hardware RV32IM & Hasil Sintesis

Inti prosesor diperluas dari **RV32I** menjadi **RV32IM** dengan pendekatan hibrida untuk menjaga batas waktu (*timing closure*) pada clock sistem **25 MHz** (periode `40,000 ns`):

* **Unit Perkalian (`MUL`, `MULH`, `MULHSU`, `MULHU`):** Diimplementasikan pada `hw/core/alu.vhd` menggunakan blok aritmatika `DSP48E1`.
* **Unit Pembagian Sekuensial (`DIV`, `DIVU`, `REM`, `REMU`):** Diimplementasikan menggunakan algoritma *shift-subtract* **32-siklus** di dalam FSM *multi-cycle* `hw/core/rv32i_core.vhd` (termasuk penanganan pembagian dengan nol dan *overflow* bertanda), sehingga memangkas jalur kritis dari `101,6 ns` menjadi `24,4 ns`.

### Utilisasi Sumber Daya & Timing (`xc7a35tcpg236-1`)

| Parameter | Terpakai / Nilai | Kapasitas Tersedia | Utilisasi / Status |
| :--- | :---: | :---: | :---: |
| **Slice LUTs** | `2.297` | `20.800` | `11,04%` |
| **Slice Registers (Flip-Flop)** | `753` | `41.600` | `1,81%` |
| **Block RAM Tile (`RAMB36E1`)** | `16` | `50` | `32,00%` |
| **DSP (`DSP48E1`)** | `12` | `90` | `13,33%` |
| **Worst Negative Slack (WNS)** | **`+15,085 ns`** | Periode `40,000 ns` | ✅ **MET** (0 *failing endpoints*) |

---

## 🛠️ Panduan Kompilasi & Eksekusi

### 1. Simulasi Desktop (PC — MSYS2 UCRT64 / SDL2)
```bash
make pc APP=game
```

### 2. Kompilasi Biner Bare-Metal RISC-V RV32IM
```bash
make rv MARCH=rv32im APP=game
```
> *Target pengujian tambahan tersedia dengan mengganti `APP=selftest` atau `APP=demo`.*

### 3. Sintesis Vivado & Pemrograman Basys 3
1. Jalankan skrip proyek dan *bitstream* pada **Tcl Console** Vivado:
   ```tcl
   source hw/vivado/create_project.tcl
   source hw/vivado/build_bitstream.tcl
   ```
2. Buka **Hardware Manager → Auto Connect → Program Device** menggunakan file [`release/rv32_game.bit`](release/rv32_game.bit).
3. Hubungkan monitor **VGA** dan **keyboard USB**, lalu turunkan sakelar **`SW15`** ke posisi bawah untuk memulai permainan.

---

## 📂 Struktur Repositori

```text
sistem-tertanam-d2-kel03-shooter/
├── hw/
│   ├── core/          # Inti prosesor RV32IM (rv32i_core.vhd, alu.vhd, rv_pkg.vhd)
│   ├── mem/           # Memori instruksi/data & program_init.vhd
│   ├── periph/        # Kontroler VGA, USB HID Keyboard, Timer, GPIO/7-Segment
│   ├── sim/           # Testbench verifikasi (tb_mul.vhd, tb_soc.vhd)
│   └── vivado/        # Skrip otomatis build proyek & bitstream Tcl
├── sw/
│   ├── common/        # HAL RISC-V & PC, driver grafis (gfx.c), libmini
│   ├── game/          # Kode sumber utama Space Shooter (game.c)
│   ├── selftest/      # Pengujian otomatis instruksi & periferal
│   └── demo/          # Demo platform awal
├── release/           # Bitstream final (rv32_game.bit), utilization.txt, timing_summary.txt
└── docs/              # Arsip dokumentasi pengujian & disassembly baseline RV32I
```