-- =============================================================================
-- tb_divider.vhd -- Testbench self-checking: divider.vhd (div, divu, rem, remu)
--
-- Untuk setiap vektor dengan funct3 = 1xx di m_vectors_pkg.vhd:
--   * beri pulsa start 1 siklus,
--   * hitung jumlah siklus sampai done = '1' (harus tepat 33),
--   * bandingkan result dengan hasil referensi Python.
-- Kasus khusus (pembagi nol, -2^31 / -1) ada di tabel vektor.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use work.m_vectors_pkg.all;
use work.tb_util_pkg.all;

entity tb_divider is
end entity tb_divider;

architecture sim of tb_divider is
  constant TCLK : time := 40 ns;                  -- 25 MHz
  constant EXPECTED_LATENCY : integer := 33;

  signal clk, rst, start, done : std_logic := '0';
  signal funct3  : std_logic_vector(2 downto 0) := "100";
  signal a, b, result : std_logic_vector(31 downto 0) := (others => '0');
  signal finished : boolean := false;
begin

  clk <= not clk after TCLK / 2 when not finished;

  dut : entity work.divider
    port map (clk => clk, rst => rst, start => start, funct3 => funct3,
              a => a, b => b, done => done, result => result);

  stim : process
    variable errors, checked, lat_bad, cycles : integer := 0;
  begin
    rst <= '1';
    wait until rising_edge(clk);
    wait until rising_edge(clk);
    rst <= '0';

    for i in VECTORS'range loop
      if VECTORS(i).op(2) = '1' then
        wait until rising_edge(clk);
        a      <= VECTORS(i).a;
        b      <= VECTORS(i).b;
        funct3 <= VECTORS(i).op;
        start  <= '1';
        wait until rising_edge(clk);              -- divider menerima operand di tepi ini
        start  <= '0';
        cycles := 0;
        loop
          wait until rising_edge(clk);
          cycles := cycles + 1;
          exit when done = '1' or cycles > 100;
        end loop;

        checked := checked + 1;
        if cycles /= EXPECTED_LATENCY then
          lat_bad := lat_bad + 1;
          report "LATENSI vektor " & integer'image(i) & ": " & integer'image(cycles) &
                 " siklus, seharusnya " & integer'image(EXPECTED_LATENCY) severity error;
        end if;
        if result /= VECTORS(i).expect then
          errors := errors + 1;
          report "SALAH vektor " & integer'image(i) &
                 ": a=" & hex32(VECTORS(i).a) & " b=" & hex32(VECTORS(i).b) &
                 " hasil=" & hex32(result) & " seharusnya=" & hex32(VECTORS(i).expect)
                 severity error;
        end if;
      end if;
    end loop;

    report "tb_divider: " & integer'image(checked) & " pembagian, " &
           integer'image(errors) & " salah hasil, " & integer'image(lat_bad) &
           " salah latensi" severity note;
    assert errors = 0 and lat_bad = 0 report "tb_divider GAGAL" severity failure;
    report "tb_divider LULUS" severity note;
    finished <= true;
    wait;
  end process stim;

end architecture sim;
