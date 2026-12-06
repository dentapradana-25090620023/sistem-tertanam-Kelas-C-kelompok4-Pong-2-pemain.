-- =============================================================================
-- tb_util_pkg.vhd -- Fungsi bantu untuk testbench (VHDL-93, tanpa to_hstring)
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

package tb_util_pkg is
  function hex32 (v : std_logic_vector(31 downto 0)) return string;
end package tb_util_pkg;

package body tb_util_pkg is
  function hex32 (v : std_logic_vector(31 downto 0)) return string is
    constant DIGITS : string(1 to 16) := "0123456789ABCDEF";
    variable r      : string(1 to 8);
    variable nib    : integer range 0 to 15;
  begin
    for i in 0 to 7 loop
      nib := to_integer(unsigned(v(31 - 4 * i downto 28 - 4 * i)));
      r(i + 1) := DIGITS(nib + 1);
    end loop;
    return r;
  end function hex32;
end package body tb_util_pkg;
