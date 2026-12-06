-- =============================================================================
-- divider.vhd -- Pembagi 32 bit iteratif (restoring division) untuk RV32M
--
-- Instruksi yang dilayani (funct3 = instr[14:12], opcode OP, funct7 = 0000001):
--   100 div    : hasil bagi, bertanda
--   101 divu   : hasil bagi, tak bertanda
--   110 rem    : sisa bagi, bertanda   (tanda sisa = tanda yang dibagi)
--   111 remu   : sisa bagi, tak bertanda
--
-- Cara kerja (satu bit hasil per siklus clock, 32 siklus):
--   1. start : operand dikunci. Bila bertanda, nilai mutlak operand diambil
--              dan tanda hasil dicatat.
--   2. RUN   : geser {rem, quo} satu bit ke kiri. Bila rem >= pembagi,
--              rem := rem - pembagi dan bit hasil = 1; bila tidak, bit hasil = 0.
--   3. DONE  : 1 siklus, done = '1', result valid. Tanda dikembalikan.
--
-- Kasus khusus sesuai spesifikasi RISC-V (Tabel 7.1 RISC-V Unprivileged ISA):
--   pembagi = 0          : hasil bagi = 0xFFFFFFFF, sisa = yang dibagi
--   -2^31 / -1 (overflow): hasil bagi = -2^31 (0x80000000), sisa = 0
--   (kasus overflow terpenuhi otomatis oleh alur nilai mutlak + negasi)
--
-- Waktu: done = '1' tepat 33 siklus setelah siklus tempat start diterima.
-- Antarmuka dengan inti: lihat keadaan S_DIV di rv32i_core.vhd.
-- Referensi: Harris & Harris RISC-V Ed., Bagian 5.2.7 (pembagi) dan 5.3.
-- =============================================================================
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity divider is
  port (
    clk    : in  std_logic;
    rst    : in  std_logic;
    start  : in  std_logic;                       -- 1 siklus; hanya diterima saat tidak sibuk
    funct3 : in  std_logic_vector(2 downto 0);
    a      : in  std_logic_vector(31 downto 0);   -- yang dibagi (rs1)
    b      : in  std_logic_vector(31 downto 0);   -- pembagi     (rs2)
    done   : out std_logic;                       -- 1 selama 1 siklus saat hasil siap
    result : out std_logic_vector(31 downto 0)
  );
end entity divider;

architecture rtl of divider is
  type dstate_t is (D_IDLE, D_RUN, D_DONE);
  signal dstate : dstate_t := D_IDLE;

  signal cnt    : unsigned(5 downto 0)  := (others => '0');
  signal rem_r  : unsigned(31 downto 0) := (others => '0');   -- sisa sementara
  signal quo_r  : unsigned(31 downto 0) := (others => '0');   -- yang dibagi -> hasil bagi
  signal dvsr   : unsigned(31 downto 0) := (others => '0');   -- pembagi (nilai mutlak)
  signal a_orig : std_logic_vector(31 downto 0) := (others => '0');
  signal is_rem : std_logic := '0';
  signal q_neg  : std_logic := '0';
  signal r_neg  : std_logic := '0';
  signal b_zero : std_logic := '0';
begin

  process (clk)
    variable a_abs, b_abs : unsigned(31 downto 0);
    variable rem_sh       : unsigned(32 downto 0);
    variable signed_op    : boolean;
  begin
    if rising_edge(clk) then
      if rst = '1' then
        dstate <= D_IDLE;
      else
        case dstate is

          when D_IDLE =>
            if start = '1' then
              signed_op := (funct3(0) = '0');          -- div/rem bertanda; divu/remu tidak
              a_abs := unsigned(a);
              b_abs := unsigned(b);
              q_neg <= '0';
              r_neg <= '0';
              if signed_op then
                if a(31) = '1' then a_abs := (not unsigned(a)) + 1; end if;
                if b(31) = '1' then b_abs := (not unsigned(b)) + 1; end if;
                q_neg <= a(31) xor b(31);
                r_neg <= a(31);
              end if;
              if b = x"00000000" then b_zero <= '1'; else b_zero <= '0'; end if;
              is_rem <= funct3(1);
              a_orig <= a;
              dvsr   <= b_abs;
              quo_r  <= a_abs;
              rem_r  <= (others => '0');
              cnt    <= (others => '0');
              dstate <= D_RUN;
            end if;

          when D_RUN =>
            rem_sh := rem_r & quo_r(31);                 -- geser kiri: bit teratas quo masuk ke rem
            if rem_sh >= unsigned'('0' & dvsr) then
              rem_r <= rem_sh(31 downto 0) - dvsr;
              quo_r <= quo_r(30 downto 0) & '1';
            else
              rem_r <= rem_sh(31 downto 0);
              quo_r <= quo_r(30 downto 0) & '0';
            end if;
            if cnt = 31 then
              dstate <= D_DONE;
            else
              cnt <= cnt + 1;
            end if;

          when D_DONE =>
            dstate <= D_IDLE;

        end case;
      end if;
    end if;
  end process;

  done <= '1' when dstate = D_DONE else '0';

  -- Hasil akhir: kembalikan tanda dan tangani pembagi nol
  process (quo_r, rem_r, q_neg, r_neg, b_zero, is_rem, a_orig)
    variable q, r : unsigned(31 downto 0);
  begin
    q := quo_r;
    r := rem_r;
    if q_neg = '1' then q := (not quo_r) + 1; end if;
    if r_neg = '1' then r := (not rem_r) + 1; end if;
    if b_zero = '1' then
      q := (others => '1');
      r := unsigned(a_orig);
    end if;
    if is_rem = '1' then
      result <= std_logic_vector(r);
    else
      result <= std_logic_vector(q);
    end if;
  end process;

end architecture rtl;
