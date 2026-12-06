-- =============================================================================
-- tb_timer.vhd -- Testbench mandiri untuk timer MMIO 1 MHz.
-- Jalankan dengan: ghdl -a --std=93c hw/periph/timer_mmio.vhd hw/sim/tb_timer.vhd
--                  ghdl -e --std=93c tb_timer
--                  ghdl -r --std=93c tb_timer --stop-time=5us
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity tb_timer is
end entity tb_timer;

architecture sim of tb_timer is
  constant TCLK : time := 40 ns;
  signal clk     : std_logic := '0';
  signal rst     : std_logic := '1';
  signal addr    : std_logic := '0';
  signal wr_en   : std_logic := '0';
  signal wr_data : std_logic_vector(31 downto 0) := (others => '0');
  signal rd_data : std_logic_vector(31 downto 0);
begin
  clk <= not clk after TCLK / 2;

  dut : entity work.timer_mmio
    port map (clk => clk, rst => rst, addr => addr,
              wr_en => wr_en, wr_data => wr_data, rd_data => rd_data);

  stimulus : process
    procedure clocks(n : natural) is
    begin
      for i in 1 to n loop
        wait until rising_edge(clk);
      end loop;
      wait for 1 ns;
    end procedure;
  begin
    -- Reset: timer starts enabled and reads zero.
    rst <= '1';
    clocks(2);
    rst <= '0';
    clocks(25);
    assert rd_data = x"00000001"
      report "FAIL: timer must increment once per 25 clocks" severity failure;

    -- Disable timer (CTRL bit 0 = 0).
    addr <= '1'; wr_data <= x"00000000"; wr_en <= '1';
    clocks(1);
    wr_en <= '0'; addr <= '0';
    clocks(50);
    assert rd_data = x"00000001"
      report "FAIL: disabled timer must hold its value" severity failure;

    -- Clear and enable (CTRL bit 1 = clear, bit 0 = enable).
    addr <= '1'; wr_data <= x"00000003"; wr_en <= '1';
    clocks(1);
    wr_en <= '0'; addr <= '0';
    wait for 1 ns;   -- beri waktu addr berubah ke '0' (COUNT) sebelum dibaca
    assert rd_data = x"00000000"
      report "FAIL: clear command must reset the counter" severity failure;
    clocks(25);
    assert rd_data = x"00000001"
      report "FAIL: timer must resume after clear+enable" severity failure;

    report "PASS: timer_mmio basic tests passed" severity note;
    wait;
  end process;
end architecture sim;
