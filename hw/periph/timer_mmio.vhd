-- =============================================================================
-- timer_mmio.vhd -- Timer MMIO sederhana untuk SoC RV32 Game Kit
-- Clock input : 25 MHz
-- Register map:
--   0x2000_0020 (read)  : penghitung waktu dalam mikrodetik (32-bit)
--   0x2000_0024 (R/W)   : bit 0 = enable, bit 1 = clear (write-1-to-clear)
-- Reset: counter=0, timer aktif.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity timer_mmio is
  port (
    clk      : in  std_logic;
    rst      : in  std_logic;
    addr     : in  std_logic; -- '0' = COUNT, '1' = CTRL
    wr_en    : in  std_logic;
    wr_data  : in  std_logic_vector(31 downto 0);
    rd_data  : out std_logic_vector(31 downto 0)
  );
end entity timer_mmio;

architecture rtl of timer_mmio is
  signal count_us : unsigned(31 downto 0) := (others => '0');
  signal div_cnt  : unsigned(4 downto 0) := (others => '0');
  signal enable   : std_logic := '1';
begin
  -- Read port is combinational; SoC registers the selected bus data.
  rd_data <= std_logic_vector(count_us) when addr = '0' else
             std_logic_vector(to_unsigned(0, 31)) & enable;

  process (clk)
  begin
    if rising_edge(clk) then
      if rst = '1' then
        count_us <= (others => '0');
        div_cnt  <= (others => '0');
        enable   <= '1';
      elsif wr_en = '1' and addr = '1' then
        enable <= wr_data(0);
        if wr_data(1) = '1' then
          count_us <= (others => '0');
          div_cnt  <= (others => '0');
        end if;
      elsif enable = '1' then
        if div_cnt = to_unsigned(24, div_cnt'length) then
          div_cnt  <= (others => '0');
          count_us <= count_us + 1;
        else
          div_cnt <= div_cnt + 1;
        end if;
      end if;
    end if;
  end process;
end architecture rtl;
