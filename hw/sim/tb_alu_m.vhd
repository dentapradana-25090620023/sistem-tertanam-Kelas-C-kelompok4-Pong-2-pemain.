-- =============================================================================
-- tb_alu_m.vhd -- Testbench self-checking: perkalian RV32M di alu.vhd
--
-- Menguji mul, mulh, mulhsu, mulhu terhadap tabel di m_vectors_pkg.vhd
-- (hasil referensi dihitung di Python oleh gen_m_vectors.py), ditambah
-- beberapa pemeriksaan regresi operasi RV32I (add, sub, sll, slt, ...).
-- Hasil: "tb_alu_m LULUS" atau berhenti dengan severity failure.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use work.rv_pkg.all;
use work.m_vectors_pkg.all;
use work.tb_util_pkg.all;

entity tb_alu_m is
end entity tb_alu_m;

architecture sim of tb_alu_m is
  signal a, b, y : std_logic_vector(31 downto 0) := (others => '0');
  signal op      : alu_op_t := ALU_ADD;
begin

  dut : entity work.alu
    port map (a => a, b => b, op => op, result => y);

  stim : process
    variable errors  : integer := 0;
    variable checked : integer := 0;
    variable aop     : alu_op_t;

    procedure check (name : string; got : std_logic_vector(31 downto 0);
                     exp : std_logic_vector(31 downto 0)) is
    begin
      checked := checked + 1;
      if got /= exp then
        errors := errors + 1;
        report "SALAH " & name & ": a=" & hex32(a) & " b=" & hex32(b) &
               " hasil=" & hex32(got) & " seharusnya=" & hex32(exp) severity error;
      end if;
    end procedure check;
  begin
    -- 1. Regresi operasi RV32I (a = 5, b = 3)
    a <= x"00000005"; b <= x"00000003";
    op <= ALU_ADD;  wait for 10 ns; check("add",  y, x"00000008");
    op <= ALU_SUB;  wait for 10 ns; check("sub",  y, x"00000002");
    op <= ALU_SLL;  wait for 10 ns; check("sll",  y, x"00000028");
    op <= ALU_SLT;  wait for 10 ns; check("slt",  y, x"00000000");
    op <= ALU_SLTU; wait for 10 ns; check("sltu", y, x"00000000");
    op <= ALU_XOR;  wait for 10 ns; check("xor",  y, x"00000006");
    op <= ALU_SRL;  wait for 10 ns; check("srl",  y, x"00000000");
    op <= ALU_SRA;  wait for 10 ns; check("sra",  y, x"00000000");
    op <= ALU_OR;   wait for 10 ns; check("or",   y, x"00000007");
    op <= ALU_AND;  wait for 10 ns; check("and",  y, x"00000001");
    a <= x"80000000"; b <= x"00000001";
    op <= ALU_SLT;  wait for 10 ns; check("slt neg",  y, x"00000001");
    op <= ALU_SLTU; wait for 10 ns; check("sltu neg", y, x"00000000");
    op <= ALU_SRL;  wait for 10 ns; check("srl neg",  y, x"40000000");
    op <= ALU_SRA;  wait for 10 ns; check("sra neg",  y, x"C0000000");

    -- 2. Perkalian: seluruh vektor dengan funct3 = 0xx
    for i in VECTORS'range loop
      if VECTORS(i).op(2) = '0' then
        if    VECTORS(i).op = "000" then aop := ALU_MUL;
        elsif VECTORS(i).op = "001" then aop := ALU_MULH;
        elsif VECTORS(i).op = "010" then aop := ALU_MULHSU;
        else                             aop := ALU_MULHU;
        end if;
        a  <= VECTORS(i).a;
        b  <= VECTORS(i).b;
        op <= aop;
        wait for 10 ns;
        check("vektor " & integer'image(i), y, VECTORS(i).expect);
      end if;
    end loop;

    report "tb_alu_m: " & integer'image(checked) & " pemeriksaan, " &
           integer'image(errors) & " salah" severity note;
    assert errors = 0 report "tb_alu_m GAGAL" severity failure;
    report "tb_alu_m LULUS" severity note;
    wait;
  end process stim;

end architecture sim;
