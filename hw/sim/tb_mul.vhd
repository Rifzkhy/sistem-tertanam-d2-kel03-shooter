-- =============================================================================
-- tb_mul.vhd -- Testbench unit ALU & Core untuk Ekstensi M (MUL/MULH/MULHSU/MULHU)
--
-- Menguji perkalian bertanda (signed), tak bertanda (unsigned), campuran
-- (signed x unsigned), serta operasi dasar RV32I agar tidak ada regresi.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;
use work.rv_pkg.all;

entity tb_mul is
end entity tb_mul;

architecture sim of tb_mul is
  signal a, b, y : std_logic_vector(31 downto 0);
  signal op      : alu_op_t;
begin

  dut : entity work.alu
    port map (a => a, b => b, op => op, result => y);

  process
    procedure check_alu(
      in_a     : std_logic_vector(31 downto 0);
      in_b     : std_logic_vector(31 downto 0);
      in_op    : alu_op_t;
      expected : std_logic_vector(31 downto 0);
      label_s  : string
    ) is
    begin
      a  <= in_a;
      b  <= in_b;
      op <= in_op;
      wait for 10 ns;
      assert y = expected
        report "GAGAL " & label_s & ": dapat 0x" &
               integer'image(to_integer(unsigned(y(31 downto 16)))) &
               "_" & integer'image(to_integer(unsigned(y(15 downto 0))))
        severity failure;
    end procedure;
  begin
    -- Uji RV32I dasar
    check_alu(x"0000000A", x"00000005", ALU_ADD,  x"0000000F", "ADD");
    check_alu(x"0000000A", x"00000005", ALU_SUB,  x"00000005", "SUB");
    check_alu(x"FFFFFFFF", x"00000001", ALU_SLT,  x"00000001", "SLT (-1 < 1)");
    check_alu(x"FFFFFFFF", x"00000001", ALU_SLTU, x"00000000", "SLTU (0xFFFFFFFF > 1)");

    -- Uji MUL (32-bit bawah)
    check_alu(x"12345678", x"00000007", ALU_MUL, x"7F6E5D48", "MUL positif");
    check_alu(x"FFFFFF9C", x"00000007", ALU_MUL, x"FFFFFD44", "MUL negatif (-100 * 7 = -700)");
    check_alu(x"80000000", x"00000002", ALU_MUL, x"00000000", "MUL overflow 32-bit");

    -- Uji MULH (signed x signed, 32-bit atas)
    -- (-1) * (-1) = +1 -> high = 0
    check_alu(x"FFFFFFFF", x"FFFFFFFF", ALU_MULH, x"00000000", "MULH (-1 * -1)");
    -- (-2^31) * (-2^31) = +2^62 = 0x4000_0000_0000_0000 -> high = 0x40000000
    check_alu(x"80000000", x"80000000", ALU_MULH, x"40000000", "MULH min_int * min_int");
    -- (-1) * (+2) = -2 = 0xFFFF_FFFF_FFFF_FFFE -> high = 0xFFFFFFFF
    check_alu(x"FFFFFFFF", x"00000002", ALU_MULH, x"FFFFFFFF", "MULH (-1 * 2)");

    -- Uji MULHU (unsigned x unsigned, 32-bit atas)
    -- 0xFFFFFFFF * 0xFFFFFFFF = 0xFFFF_FFFE_0000_0001 -> high = 0xFFFFFFFE
    check_alu(x"FFFFFFFF", x"FFFFFFFF", ALU_MULHU, x"FFFFFFFE", "MULHU max_u32 * max_u32");
    -- 0x80000000 * 0x00000002 = 0x0000_0001_0000_0000 -> high = 0x00000001
    check_alu(x"80000000", x"00000002", ALU_MULHU, x"00000001", "MULHU 2^31 * 2");

    -- Uji MULHSU (signed x unsigned, 32-bit atas)
    -- (-1 signed) * (0xFFFFFFFF unsigned) = -(2^32 - 1) = 0xFFFF_FFFF_0000_0001 -> high = 0xFFFFFFFF
    check_alu(x"FFFFFFFF", x"FFFFFFFF", ALU_MULHSU, x"FFFFFFFF", "MULHSU (-1 * max_u32)");
    -- (-2^31 signed) * (2^31 unsigned) = -2^62 = 0xC000_0000_0000_0000 -> high = 0xC0000000
    check_alu(x"80000000", x"80000000", ALU_MULHSU, x"C0000000", "MULHSU (-2^31 * 2^31)");

    -- Uji DIV (signed)
    -- -100 / 7 = -14 (0xFFFFFFF2)
    check_alu(x"FFFFFF9C", x"00000007", ALU_DIV,  x"FFFFFFF2", "DIV (-100 / 7)");
    -- Pembagian dengan nol: a / 0 = -1 (0xFFFFFFFF)
    check_alu(x"12345678", x"00000000", ALU_DIV,  x"FFFFFFFF", "DIV oleh nol");
    -- Overflow signed: -2147483648 / -1 = -2147483648 (0x80000000)
    check_alu(x"80000000", x"FFFFFFFF", ALU_DIV,  x"80000000", "DIV overflow");

    -- Uji DIVU (unsigned)
    -- 0xFFFFFFFF / 3 = 0x55555555
    check_alu(x"FFFFFFFF", x"00000003", ALU_DIVU, x"55555555", "DIVU (max_u32 / 3)");
    -- Pembagian dengan nol: a / 0 = 0xFFFFFFFF
    check_alu(x"0000000A", x"00000000", ALU_DIVU, x"FFFFFFFF", "DIVU oleh nol");

    -- Uji REM (signed)
    -- -100 rem 7 = -2 (0xFFFFFFFE)
    check_alu(x"FFFFFF9C", x"00000007", ALU_REM,  x"FFFFFFFE", "REM (-100 % 7)");
    -- Sisa bagi dengan nol: a rem 0 = a
    check_alu(x"FFFFFF9C", x"00000000", ALU_REM,  x"FFFFFF9C", "REM oleh nol");
    -- Overflow signed: -2147483648 rem -1 = 0
    check_alu(x"80000000", x"FFFFFFFF", ALU_REM,  x"00000000", "REM overflow");

    -- Uji REMU (unsigned)
    -- 0xFFFFFFFF rem 10 = 5
    check_alu(x"FFFFFFFF", x"0000000A", ALU_REMU, x"00000005", "REMU (max_u32 % 10)");
    -- Sisa bagi dengan nol: a rem 0 = a
    check_alu(x"12345678", x"00000000", ALU_REMU, x"12345678", "REMU oleh nol");

    report "tb_mul: SEMUA UJI PERKALIAN & PEMBAGIAN RV32IM LULUS" severity note;
    wait;
  end process;

end architecture sim;
