# \# Penembak Luar Angkasa Mini (Space Shooter) — Konsol Game 2D RISC-V RV32IM pada FPGA Basys 3

# 

# Proyek Akhir Mata Kuliah \*\*Sistem Tertanam\*\* — Implementasi arsitektur prosesor \*\*RISC-V 32-bit (RV32IM)\*\* \*multi-cycle\* pada papan FPGA \*\*Digilent Basys 3\*\* untuk menjalankan permainan \*Space Shooter\* dengan keluaran video \*\*VGA 640×480\*\* (\*framebuffer\* 160×120), masukan \*\*keyboard USB HID\*\*, tampilan skor \*real-time\* pada \*\*7-segment display\*\*, serta indikator nyawa pada \*\*LED\*\*.

# 

# \- \*\*Video Demonstrasi (YouTube):\*\* https://youtu.be/A-50Lnmej7E

# \- \*\*Repositori GitHub:\*\* https://github.com/Rifzkhy/sistem-tertanam-d2-kel03-shooter

# 

# \---

# 

# \## Anggota Kelompok 03 — Kelas D2

# 

# | No | Nama Lengkap | NIM |

# | :-: | :--- | :---: |

# | 1 | Murniati | 25090620052 |

# | 2 | Muhammad Rifzkhy All Fhayed | 25090620055 |

# | 3 | Nafys Mawlana Rahman | 25090620056 |

# | 4 | Bayu Aji Wibowo | 25090620058 |

# 

# \*\*Program Studi Sarjana Terapan (D4) Teknik Elektronika\*\*  

# Fakultas Vokasi — Universitas Negeri Yogyakarta (2026)

# 

# \---

# 

# \## Fitur Permainan (`sw/game/game.c`)

# 

# \- \*\*4 State Lengkap:\*\* `ST\_MENU` (layar judul \& panduan kontrol), `ST\_PLAY` (arena permainan 60 FPS sinkron \*vsync\*), `ST\_PAUSE` (jeda permainan), dan `ST\_GAMEOVER` (status `MENANG!` / `KALAH!` dengan \*restart\* instan tanpa reset board).

# \- \*\*Kontrol Keyboard USB:\*\*

# &#x20; - `A` / `D` atau `Panah Kiri` / `Panah Kanan` : Menggerakkan pesawat pemain

# &#x20; - `Spasi` : Menembakkan peluru (maksimal 3 peluru aktif bersamaan)

# &#x20; - `P` : Jeda (\*Pause\*) / lanjutkan permainan

# &#x20; - `Enter` : Mulai permainan baru atau mengulang setelah \*Game Over\*

# \- \*\*Mekanika \& Bonus:\*\*

# &#x20; - 3 gelombang (\*wave\*) serangan musuh dengan 3 desain \*sprite\* dan warna berbeda tiap baris (`3 × 8 = 24` musuh).

# &#x20; - Tembakan balik musuh secara acak menggunakan pembangkit bilangan acak LFSR (`rand16()`).

# &#x20; - Peningkatan kecepatan gerak dan frekuensi tembakan musuh pada setiap \*wave\*.

# &#x20; - \*Anti-flicker rendering\* (hanya menghapus koordinat piksel lama objek tanpa memanggil `fb\_clear()` di dalam \*loop\* permainan).

# 

# \---

# 

# \## Pengembangan Hardware RV32IM (`hw/core/`)

# 

# Inti prosesor diperluas dari \*\*RV32I\*\* menjadi \*\*RV32IM\*\* dengan dukungan penuh instruksi perkalian dan pembagian perangkat keras:

# \- \*\*Perkalian Hardware (`MUL`, `MULH`, `MULHSU`, `MULHU`):\*\* Diimplementasikan pada `hw/core/alu.vhd` memanfaatkan blok aritmatika `DSP48E1`.

# \- \*\*Pembagian \& Sisa Bagi Sekuensial (`DIV`, `DIVU`, `REM`, `REMU`):\*\* Diimplementasikan menggunakan algoritma \*shift-subtract\* 32-siklus di dalam FSM \*multi-cycle\* `hw/core/rv32i\_core.vhd` (termasuk penanganan pembagian dengan nol dan \*overflow\* bertanda).

# 

# \### Ringkasan Utilisasi Sumber Daya \& Timing FPGA (Basys 3 `xc7a35tcpg236-1`)

# 

# | Metrik | Terpakai / Nilai | Tersedia | Persentase / Status |

# | :--- | :---: | :---: | :---: |

# | \*\*Slice LUTs\*\* | 2.297 | 20.800 | 11,04% |

# | \*\*Slice Registers (Flip-Flop)\*\* | 753 | 41.600 | 1,81% |

# | \*\*Block RAM Tile (`RAMB36E1`)\*\* | 16 | 50 | 32,00% |

# | \*\*DSP (`DSP48E1`)\*\* | 12 | 90 | 13,33% |

# | \*\*Worst Negative Slack (WNS)\*\* | \*\*+15,085 ns\*\* | Periode 40,000 ns (25 MHz) | \*\*MET\*\* (0 \*failing endpoints\*) |

# 

# \---

# 

# \## Cara Kompilasi \& Menjalankan

# 

# \### 1. Simulasi Desktop (PC via MSYS2 UCRT64 / SDL2)

# ```bash

# make pc APP=game

# ```

# 

# \### 2. Kompilasi Biner RISC-V RV32IM (`program\_init.vhd`)

# ```bash

# make rv MARCH=rv32im APP=game

# ```

# \*(Tersedia juga target pengujian `APP=selftest` dan `APP=demo`).\*

# 

# \### 3. Sintesis Vivado \& Upload ke Board Basys 3

# 1\. Jalankan skrip proyek dan bitstream pada \*\*Tcl Console\*\* Vivado:

# &#x20;  ```tcl

# &#x20;  source hw/vivado/create\_project.tcl

# &#x20;  source hw/vivado/build\_bitstream.tcl

# &#x20;  ```

# 2\. Buka \*\*Hardware Manager → Auto Connect → Program Device\*\* menggunakan `release/rv32\_game.bit`.

# 3\. Turunkan sakelar \*\*`SW15`\*\* pada board Basys 3 ke posisi bawah untuk menjalankan prosesor.

# 

# \---

# 

# \## Struktur Repositori

# 

# \- `hw/` — Kode sumber RTL VHDL (`core/`, `mem/`, `periph/`, `top/`), \*constraint\* `basys3.xdc`, skrip Tcl Vivado, dan \*testbench\* simulasi (`hw/sim/tb\_mul.vhd`).

# \- `sw/` — Kode sumber perangkat lunak C (`game/game.c`, `selftest/`, `demo/`, serta lapisan abstraksi `common/`).

# \- `release/` — Hasil akhir implementasi FPGA (`rv32\_game.bit`, `utilization.txt`, dan `timing\_summary.txt`).

# \- `docs/` — Arsip dokumentasi pengujian dan \*baseline disassembly\* RV32I.

