-- =============================================================================
-- tb_core_m.vhd -- Testbench self-checking: inti RV32IM lengkap
--
-- Menjalankan program mesin hasil gen_m_vectors.py (core_m_prog_pkg.vhd) pada
-- rv32i_core dengan memori model (baca sinkron seperti BRAM). Program memakai
-- mul, mulh, mulhsu, mulhu, div, divu, rem, remu pada banyak pasangan operand,
-- menyimpan tiap hasil ke RAM, lalu berhenti dengan ecall. Setelah inti
-- berhenti (halted = '1'), isi RAM dibandingkan dengan hasil referensi Python.
-- Juga menguji: hasil div dipakai langsung oleh instruksi berikutnya, dan
-- div dengan tujuan x0 tidak mengubah apa pun.
--
-- Generic ENABLE_M = false: menguji inti RV32I murni -> inti harus berhenti
-- pada instruksi M pertama (tak dikenal) tanpa menulis hasil apa pun.
--   make: ghdl -r tb_core_m -gENABLE_M=false
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;
use work.rv_pkg.all;
use work.core_m_prog_pkg.all;
use work.tb_util_pkg.all;

entity tb_core_m is
  generic (
    ENABLE_M : boolean := true
  );
end entity tb_core_m;

architecture sim of tb_core_m is
  constant TCLK      : time    := 40 ns;           -- 25 MHz
  constant MEM_WORDS : integer := 512;             -- 2 KB ROM dan 2 KB RAM model

  signal clk : std_logic := '0';
  signal rst : std_logic := '1';
  signal imem_addr, imem_rdata : std_logic_vector(31 downto 0) := (others => '0');
  signal dmem_addr, dmem_wdata, dmem_rdata : std_logic_vector(31 downto 0) := (others => '0');
  signal dmem_we : std_logic_vector(3 downto 0);
  signal dmem_re, halted : std_logic;
  signal pc_out : std_logic_vector(31 downto 0);
  signal finished : boolean := false;

  function init_rom return word_array_t is
    variable r : word_array_t(0 to MEM_WORDS - 1) := (others => (others => '0'));
  begin
    for i in 0 to PROG_LEN - 1 loop
      r(i) := PROG(i);
    end loop;
    return r;
  end function init_rom;
begin

  clk <= not clk after TCLK / 2 when not finished;

  dut : entity work.rv32i_core
    generic map (ENABLE_M => ENABLE_M)
    port map (clk => clk, rst => rst,
              imem_addr => imem_addr, imem_rdata => imem_rdata,
              dmem_addr => dmem_addr, dmem_wdata => dmem_wdata, dmem_we => dmem_we,
              dmem_re => dmem_re, dmem_rdata => dmem_rdata,
              halted => halted, pc_out => pc_out);

  -- reset
  process
  begin
    rst <= '1';
    wait for 10 * TCLK;
    wait until rising_edge(clk);
    rst <= '0';
    wait;
  end process;

  -- Memori model (baca sinkron 1 siklus, tulis dengan byte enable) + pemeriksa
  mem : process (clk)
    variable rom : word_array_t(0 to MEM_WORDS - 1) := init_rom;
    variable ram : word_array_t(0 to MEM_WORDS - 1) := (others => (others => '0'));
    variable ia, da : integer range 0 to MEM_WORDS - 1 := 0;
    variable errors : integer;
    variable w      : std_logic_vector(31 downto 0);
    variable cycles : integer := 0;
  begin
    if rising_edge(clk) then
      ia := to_integer(unsigned(imem_addr(10 downto 2)));
      da := to_integer(unsigned(dmem_addr(10 downto 2)));
      imem_rdata <= rom(ia);
      dmem_rdata <= ram(da);                       -- read-first, seperti BRAM
      for i in 0 to 3 loop
        if dmem_we(i) = '1' then
          ram(da)(8 * i + 7 downto 8 * i) := dmem_wdata(8 * i + 7 downto 8 * i);
        end if;
      end loop;

      if rst = '0' and not finished then
        cycles := cycles + 1;
      end if;

      if halted = '1' and not finished then
        errors := 0;
        if ENABLE_M then
          for i in 0 to RES_LEN - 1 loop
            w := ram(i);
            if w /= EXPECTED(i) then
              errors := errors + 1;
              report "SALAH word " & integer'image(i) & ": hasil=" & hex32(w) &
                     " seharusnya=" & hex32(EXPECTED(i)) severity error;
            end if;
          end loop;
          report "tb_core_m: " & integer'image(RES_LEN) & " hasil diperiksa, " &
                 integer'image(errors) & " salah; selesai dalam " &
                 integer'image(cycles) & " siklus" severity note;
        else
          if ram(0) /= x"00000000" then
            errors := errors + 1;
            report "ENABLE_M=false tetapi instruksi M tetap dijalankan" severity error;
          end if;
          report "tb_core_m (ENABLE_M=false): inti berhenti pada instruksi M pertama" severity note;
        end if;
        assert errors = 0 report "tb_core_m GAGAL" severity failure;
        report "tb_core_m LULUS" severity note;
        finished <= true;
      end if;
    end if;
  end process mem;

  -- Pengaman: inti harus berhenti (ecall) dalam waktu wajar
  watchdog : process
  begin
    wait for 3 ms;
    assert finished report "tb_core_m: TIMEOUT, inti tidak berhenti" severity failure;
    wait;
  end process watchdog;

end architecture sim;
