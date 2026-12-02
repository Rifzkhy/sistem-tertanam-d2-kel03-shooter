-- =============================================================================
-- tb_div.vhd -- Testbench Core RV32IM untuk Divider Sekuensial 32-Siklus
--
-- Menjalankan program mesin mini pada rv32i_core untuk menguji instruksi:
--   DIV, DIVU, REM, REMU (termasuk pembagian nol dan overflow -2^31 / -1)
-- lalu memverifikasi nilai yang ditulis ke bus dmem_wdata melalui SW.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;
use work.rv_pkg.all;

entity tb_div is
end entity tb_div;

architecture sim of tb_div is
  constant TCLK : time := 40 ns; -- 25 MHz

  signal clk        : std_logic := '0';
  signal rst        : std_logic := '1';
  signal imem_addr  : std_logic_vector(31 downto 0);
  signal imem_rdata : std_logic_vector(31 downto 0) := (others => '0');
  signal dmem_addr  : std_logic_vector(31 downto 0);
  signal dmem_wdata : std_logic_vector(31 downto 0);
  signal dmem_we    : std_logic_vector(3 downto 0);
  signal dmem_re    : std_logic;
  signal halted     : std_logic;
  signal pc_out     : std_logic_vector(31 downto 0);
  signal done       : boolean := false;

  -- Helper encoding R-type M-ext: funct7=0000001, rs2, rs1, funct3, rd, 0110011
  function rtype_m(f3 : std_logic_vector(2 downto 0); rd, rs1, rs2 : integer)
    return std_logic_vector is
  begin
    return "0000001" &
           std_logic_vector(to_unsigned(rs2, 5)) &
           std_logic_vector(to_unsigned(rs1, 5)) &
           f3 &
           std_logic_vector(to_unsigned(rd, 5)) &
           "0110011";
  end function;

  -- Helper encoding ADDI: imm[11:0], rs1, 000, rd, 0010011
  function addi(rd, rs1, imm : integer) return std_logic_vector is
  begin
    return std_logic_vector(to_signed(imm, 12)) &
           std_logic_vector(to_unsigned(rs1, 5)) &
           "000" &
           std_logic_vector(to_unsigned(rd, 5)) &
           "0010011";
  end function;

  -- Helper encoding LUI: imm[31:12], rd, 0110111
  function lui(rd : integer; imm20 : std_logic_vector(19 downto 0)) return std_logic_vector is
  begin
    return imm20 & std_logic_vector(to_unsigned(rd, 5)) & "0110111";
  end function;

  -- Helper encoding SW: rs2 -> mem[rs1 + off]
  function sw(rs2, rs1, off : integer) return std_logic_vector is
    variable imm : std_logic_vector(11 downto 0);
  begin
    imm := std_logic_vector(to_signed(off, 12));
    return imm(11 downto 5) &
           std_logic_vector(to_unsigned(rs2, 5)) &
           std_logic_vector(to_unsigned(rs1, 5)) &
           "010" &
           imm(4 downto 0) &
           "0100011";
  end function;

  type rom_t is array (0 to 31) of std_logic_vector(31 downto 0);
  constant PROG : rom_t := (
    0  => addi(1, 0, -100),               -- x1 = -100 (0xFFFFFF9C)
    1  => addi(2, 0, 7),                  -- x2 = 7
    2  => addi(3, 0, -1),                 -- x3 = -1 (0xFFFFFFFF)
    3  => lui(4, x"80000"),               -- x4 = 0x80000000 (-2^31)
    4  => addi(5, 0, 3),                  -- x5 = 3
    5  => addi(6, 0, 10),                 -- x6 = 10

    -- 1) DIV x10, x1, x2 -> -14 (0xFFFFFFF2)
    6  => rtype_m("100", 10, 1, 2),
    7  => sw(10, 0, 0),
    -- 2) REM x11, x1, x2 -> -2 (0xFFFFFFFE)
    8  => rtype_m("110", 11, 1, 2),
    9  => sw(11, 0, 4),
    -- 3) DIVU x12, x3, x5 -> 0x55555555
    10 => rtype_m("101", 12, 3, 5),
    11 => sw(12, 0, 8),
    -- 4) REMU x13, x3, x6 -> 5
    12 => rtype_m("111", 13, 3, 6),
    13 => sw(13, 0, 12),
    -- 5) DIV oleh nol: DIV x14, x1, x0 -> 0xFFFFFFFF
    14 => rtype_m("100", 14, 1, 0),
    15 => sw(14, 0, 16),
    -- 6) REM oleh nol: REM x15, x1, x0 -> -100 (0xFFFFFF9C)
    16 => rtype_m("110", 15, 1, 0),
    17 => sw(15, 0, 20),
    -- 7) Overflow signed DIV: DIV x16, x4, x3 -> 0x80000000
    18 => rtype_m("100", 16, 4, 3),
    19 => sw(16, 0, 24),
    -- 8) Overflow signed REM: REM x17, x4, x3 -> 0x00000000
    20 => rtype_m("110", 17, 4, 3),
    21 => sw(17, 0, 28),

    22 => x"00000073",                    -- ecall -> halt
    others => x"00000013"                 -- nop
  );
begin

  clk <= not clk after TCLK / 2 when not done;

  u_core : entity work.rv32i_core
    port map (
      clk        => clk,
      rst        => rst,
      imem_addr  => imem_addr,
      imem_rdata => imem_rdata,
      dmem_addr  => dmem_addr,
      dmem_wdata => dmem_wdata,
      dmem_we    => dmem_we,
      dmem_re    => dmem_re,
      dmem_rdata => (others => '0'),
      halted     => halted,
      pc_out     => pc_out
    );

  -- Memori instruksi sinkron (latensi 1 siklus, sama seperti main_mem)
  process (clk)
    variable idx : integer;
  begin
    if rising_edge(clk) then
      idx := to_integer(unsigned(imem_addr(6 downto 2)));
      imem_rdata <= PROG(idx);
    end if;
  end process;

  -- Stimulus & pemeriksaan hasil SW
  process
    type exp_t is array (0 to 7) of std_logic_vector(31 downto 0);
    constant EXPECTED : exp_t := (
      0 => x"FFFFFFF2", -- DIV (-100 / 7)
      1 => x"FFFFFFFE", -- REM (-100 % 7)
      2 => x"55555555", -- DIVU (0xFFFFFFFF / 3)
      3 => x"00000005", -- REMU (0xFFFFFFFF % 10)
      4 => x"FFFFFFFF", -- DIV oleh nol
      5 => x"FFFFFF9C", -- REM oleh nol
      6 => x"80000000", -- DIV overflow
      7 => x"00000000"  -- REM overflow
    );
    variable seen : integer := 0;
    variable slot : integer;
  begin
    rst <= '1';
    wait for 5 * TCLK;
    wait until rising_edge(clk);
    rst <= '0';

    while halted = '0' loop
      wait until rising_edge(clk);
      if dmem_we = "1111" then
        slot := to_integer(unsigned(dmem_addr(4 downto 2)));
        assert dmem_wdata = EXPECTED(slot)
          report "GAGAL DIV slot " & integer'image(slot)
          severity failure;
        seen := seen + 1;
      end if;
    end loop;

    assert seen = 8
      report "GAGAL: jumlah hasil SW tidak sesuai"
      severity failure;

    report "tb_div: SEMUA 8 UJI DIV/DIVU/REM/REMU MULTI-CYCLE LULUS" severity note;
    done <= true;
    wait;
  end process;

end architecture sim;
