#!/usr/bin/env python3
"""
gen_m_vectors.py -- membangkitkan data uji RV32M untuk testbench VHDL.

Hasil yang diharapkan dihitung di Python (referensi bebas, BUKAN dari VHDL),
sehingga testbench membandingkan rancangan VHDL dengan sumber kedua.

Keluaran:
  hw/sim/m_vectors_pkg.vhd      tabel (op, a, b, hasil) untuk tb_alu_m dan tb_divider
  hw/sim/core_m_prog_pkg.vhd    program mesin RV32IM + isi memori yang diharapkan
                                untuk tb_core_m (uji lewat inti lengkap)

Jalankan ulang bila daftar nilai uji diubah:   python3 hw/sim/gen_m_vectors.py
Pustaka: hanya Python 3 standar.
"""
import os, sys

M32 = 0xFFFFFFFF

def s32(x):
    x &= M32
    return x - (1 << 32) if x & 0x80000000 else x

# --------------------------------------------------------------------------
# Spesifikasi RV32M (RISC-V Unprivileged ISA, bab "M" Extension)
# --------------------------------------------------------------------------
def ref(op, a, b):
    """op = funct3 (0..7). a, b = bilangan 32 bit tak bertanda. Kembalikan 32 bit."""
    sa, sb = s32(a), s32(b)
    if op == 0:   return (sa * sb) & M32                       # mul
    if op == 1:   return ((sa * sb) >> 32) & M32               # mulh
    if op == 2:   return ((sa * b) >> 32) & M32                # mulhsu
    if op == 3:   return ((a * b) >> 32) & M32                 # mulhu
    if op == 4:                                                # div
        if b == 0: return M32
        if sa == -(1 << 31) and sb == -1: return a            # overflow
        q = abs(sa) // abs(sb)
        return (q if (sa < 0) == (sb < 0) else -q) & M32
    if op == 5:                                                # divu
        return M32 if b == 0 else (a // b) & M32
    if op == 6:                                                # rem
        if b == 0: return a
        if sa == -(1 << 31) and sb == -1: return 0
        r = abs(sa) % abs(sb)
        return (-r if sa < 0 else r) & M32
    if op == 7:                                                # remu
        return a if b == 0 else (a % b) & M32
    raise ValueError(op)

OPNAME = ["mul", "mulh", "mulhsu", "mulhu", "div", "divu", "rem", "remu"]

# --------------------------------------------------------------------------
# Nilai uji
# --------------------------------------------------------------------------
UNIT_VALUES = [0x00000000, 0x00000001, 0x00000002, 0x00000003, 0x00000007, 0x0000000A,
               0xFFFFFFFF, 0xFFFFFFF9, 0xFFFFFFFD, 0x7FFFFFFF, 0x80000000, 0x80000001,
               0x12345678, 0x9ABCDEF0, 0x0000FFFF, 0xFFFF0000]

CORE_PAIRS = [(7, 3), (0xFFFFFFF9, 3), (7, 0xFFFFFFFD), (0xFFFFFFF9, 0xFFFFFFFD),
              (0x80000000, 0xFFFFFFFF), (0x80000000, 1), (5, 0), (0xFFFFFFFB, 0),
              (0xFFFFFFFF, 0xFFFFFFFF), (0x12345678, 0x9ABCDEF0), (0x7FFFFFFF, 2),
              (0, 0), (100000, 25), (0xDEADBEEF, 0x0000FFFF), (1, 0x80000000), (0x80000001, 2)]

# --------------------------------------------------------------------------
# Assembler mini (hanya instruksi yang dipakai)
# --------------------------------------------------------------------------
def r_type(f7, rs2, rs1, f3, rd, opc): return (f7 << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | opc
def i_type(imm, rs1, f3, rd, opc):     return ((imm & 0xFFF) << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | opc
def s_type(imm, rs2, rs1, f3, opc):    return (((imm >> 5) & 0x7F) << 25) | (rs2 << 20) | (rs1 << 15) | (f3 << 12) | ((imm & 0x1F) << 7) | opc
def u_type(imm20, rd, opc):            return ((imm20 & 0xFFFFF) << 12) | (rd << 7) | opc

def lui(rd, imm20):       return u_type(imm20, rd, 0x37)
def addi(rd, rs1, imm):   return i_type(imm, rs1, 0, rd, 0x13)
def add(rd, rs1, rs2):    return r_type(0x00, rs2, rs1, 0, rd, 0x33)
def mext(f3, rd, rs1, rs2): return r_type(0x01, rs2, rs1, f3, rd, 0x33)    # funct7 = 0000001
def sw(rs2, rs1, imm):    return s_type(imm, rs2, rs1, 2, 0x23)
ECALL = 0x00000073

def li(rd, val):
    """lui + addi (selalu 2 instruksi)."""
    val &= M32
    lo = ((val & 0xFFF) ^ 0x800) - 0x800
    hi = ((val - lo) >> 12) & 0xFFFFF
    return [lui(rd, hi), addi(rd, rd, lo)]

# --------------------------------------------------------------------------
def write_vectors(path):
    rows = []
    for a in UNIT_VALUES:
        for b in UNIT_VALUES:
            for op in range(8):
                rows.append((op, a, b, ref(op, a, b)))
    with open(path, "w") as f:
        f.write("-- DIBANGKITKAN OTOMATIS oleh gen_m_vectors.py -- jangan diedit manual\n")
        f.write("library ieee;\nuse ieee.std_logic_1164.all;\n\n")
        f.write("package m_vectors_pkg is\n")
        f.write("  type vec_t is record\n")
        f.write("    op     : std_logic_vector(2 downto 0);    -- funct3 (000=mul ... 111=remu)\n")
        f.write("    a      : std_logic_vector(31 downto 0);\n")
        f.write("    b      : std_logic_vector(31 downto 0);\n")
        f.write("    expect : std_logic_vector(31 downto 0);\n")
        f.write("  end record;\n")
        f.write("  type vec_array_t is array (natural range <>) of vec_t;\n")
        f.write("  constant N_VEC : integer := %d;\n" % len(rows))
        f.write("  constant VECTORS : vec_array_t(0 to %d) := (\n" % (len(rows) - 1))
        for i, (op, a, b, e) in enumerate(rows):
            sep = "," if i < len(rows) - 1 else ""
            f.write('    ("%s", x"%08X", x"%08X", x"%08X")%s  -- %s\n'
                    % (format(op, "03b"), a, b, e, sep, OPNAME[op]))
        f.write("  );\nend package m_vectors_pkg;\n")
    return rows

def build_core_program():
    prog, expected = [], []
    def store(reg):
        off = 4 * len(expected)
        assert off <= 2044
        prog.append(sw(reg, 0, off))
    for a, b in CORE_PAIRS:
        prog += li(1, a) + li(2, b)
        for op in range(8):
            prog.append(mext(op, 3, 1, 2))
            store(3)
            expected.append(ref(op, a, b))
    # rantai ketergantungan: div -> rem -> mul -> add (hasil dipakai langsung)
    prog += li(1, 100) + li(2, 7)
    prog.append(mext(4, 3, 1, 2))      # x3 = 100 / 7 = 14
    prog.append(mext(6, 4, 1, 2))      # x4 = 100 % 7 = 2
    prog.append(mext(0, 5, 3, 2))      # x5 = 14 * 7  = 98
    prog.append(add(6, 5, 4))          # x6 = 98 + 2  = 100
    store(6); expected.append(100)
    # tujuan x0 tidak boleh berubah walau div selesai
    prog.append(mext(4, 0, 1, 2))      # div x0, x1, x2
    store(0); expected.append(0)
    prog.append(ECALL)
    return prog, expected

def write_core_pkg(path, prog, expected):
    with open(path, "w") as f:
        f.write("-- DIBANGKITKAN OTOMATIS oleh gen_m_vectors.py -- jangan diedit manual\n")
        f.write("library ieee;\nuse ieee.std_logic_1164.all;\nuse work.rv_pkg.all;\n\n")
        f.write("package core_m_prog_pkg is\n")
        f.write("  constant PROG_LEN : integer := %d;     -- jumlah instruksi\n" % len(prog))
        f.write("  constant RES_LEN  : integer := %d;     -- jumlah word hasil di RAM (alamat 0..)\n" % len(expected))
        f.write("  constant PROG : word_array_t(0 to %d) := (\n" % (len(prog) - 1))
        for i, w in enumerate(prog):
            f.write('    x"%08X"%s\n' % (w, "," if i < len(prog) - 1 else ""))
        f.write("  );\n")
        f.write("  constant EXPECTED : word_array_t(0 to %d) := (\n" % (len(expected) - 1))
        for i, w in enumerate(expected):
            f.write('    x"%08X"%s\n' % (w, "," if i < len(expected) - 1 else ""))
        f.write("  );\nend package core_m_prog_pkg;\n")

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    rows = write_vectors(os.path.join(here, "m_vectors_pkg.vhd"))
    prog, exp = build_core_program()
    write_core_pkg(os.path.join(here, "core_m_prog_pkg.vhd"), prog, exp)
    print("m_vectors_pkg.vhd   : %d vektor" % len(rows))
    print("core_m_prog_pkg.vhd : %d instruksi, %d hasil" % (len(prog), len(exp)))
