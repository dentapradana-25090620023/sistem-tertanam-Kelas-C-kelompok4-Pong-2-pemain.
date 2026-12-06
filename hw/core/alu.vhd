-- =============================================================================
-- alu.vhd -- ALU 32-bit untuk RV32IM
-- Operasi: add sub sll slt sltu xor srl sra or and mul mulh mulhsu mulhu
--
-- Perkalian KOMBINASIONAL dengan SATU pengali 33 x 33 bit bertanda yang melayani
-- keempat varian (bit ke-33 = bit tanda operand, atau 0 bila operand tak bertanda):
--   mul    : bertanda x bertanda      -> hasil[31:0]
--   mulh   : bertanda x bertanda      -> hasil[63:32]
--   mulhsu : bertanda x tak bertanda  -> hasil[63:32]
--   mulhu  : tak bertanda x tak bertanda -> hasil[63:32]
-- Pembagian (div divu rem remu) ada di divider.vhd.
-- Referensi: Harris & Harris RISC-V Ed., Bagian 5.2.4 dan Tabel 7.3
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;
use work.rv_pkg.all;

entity alu is
  port (
    a      : in  std_logic_vector(31 downto 0);
    b      : in  std_logic_vector(31 downto 0);
    op     : in  alu_op_t;
    result : out std_logic_vector(31 downto 0)
  );
end entity alu;

architecture rtl of alu is
  signal a_sgn, b_sgn : std_logic;          -- 1 = operand diperlakukan bertanda
  signal a_ext, b_ext : signed(32 downto 0);
  signal prod         : signed(65 downto 0);
begin
  a_sgn <= '0' when op = ALU_MULHU else '1';
  b_sgn <= '1' when (op = ALU_MUL or op = ALU_MULH) else '0';
  a_ext <= signed(std_logic_vector'((a(31) and a_sgn) & a));
  b_ext <= signed(std_logic_vector'((b(31) and b_sgn) & b));
  prod  <= a_ext * b_ext;

  process (a, b, op, prod)
    variable sh : integer range 0 to 31;
  begin
    sh := to_integer(unsigned(b(4 downto 0)));
    case op is
      when ALU_ADD  => result <= std_logic_vector(unsigned(a) + unsigned(b));
      when ALU_SUB  => result <= std_logic_vector(unsigned(a) - unsigned(b));
      when ALU_SLL  => result <= std_logic_vector(shift_left(unsigned(a), sh));
      when ALU_SLT  =>
        if signed(a) < signed(b) then result <= x"00000001"; else result <= x"00000000"; end if;
      when ALU_SLTU =>
        if unsigned(a) < unsigned(b) then result <= x"00000001"; else result <= x"00000000"; end if;
      when ALU_XOR  => result <= a xor b;
      when ALU_SRL  => result <= std_logic_vector(shift_right(unsigned(a), sh));
      when ALU_SRA  => result <= std_logic_vector(shift_right(signed(a), sh));
      when ALU_OR   => result <= a or b;
      when ALU_AND  => result <= a and b;
      when ALU_MUL    => result <= std_logic_vector(prod(31 downto 0));
      when ALU_MULH   => result <= std_logic_vector(prod(63 downto 32));
      when ALU_MULHSU => result <= std_logic_vector(prod(63 downto 32));
      when ALU_MULHU  => result <= std_logic_vector(prod(63 downto 32));
      when others   => result <= (others => '0');
    end case;
  end process;
end architecture rtl;