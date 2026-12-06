#!/usr/bin/env python3
"""
check_model.py -- uji model Python yang meniru ALGORITMA VHDL (tanpa simulator VHDL).

Tujuan: memastikan ALGORITMA di alu.vhd (pengali 33x33) dan divider.vhd
(restoring division, 33 siklus) sudah benar terhadap spesifikasi RV32M, serta
memastikan program mesin di core_m_prog_pkg.vhd memang berisi instruksi yang
dimaksud. Ini melengkapi, bukan menggantikan, simulasi VHDL (run_tests.sh).

Jalankan: python3 hw/sim/check_model.py
"""
import random, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_m_vectors import ref, UNIT_VALUES, build_core_program, M32, s32

# --- meniru alu.vhd: pengali bertanda 33 x 33 bit -> 66 bit --------------------
def alu_mul(op, a, b):
    a_sgn = 0 if op == 3 else 1                    # mulhu: a tak bertanda
    b_sgn = 1 if op in (0, 1) else 0               # mul, mulh: b bertanda
    a_ext = a | ((a >> 31) & a_sgn) << 32          # bit ke-33
    b_ext = b | ((b >> 31) & b_sgn) << 32
    def to_signed33(x): return x - (1 << 33) if x & (1 << 32) else x
    prod = to_signed33(a_ext) * to_signed33(b_ext)
    prod &= (1 << 66) - 1
    return prod & M32 if op == 0 else (prod >> 32) & M32

# --- meniru divider.vhd: kembalikan (hasil, jumlah siklus RUN+DONE) -----------
def divider(funct3, a, b):
    signed_op = (funct3 & 1) == 0
    a_abs, b_abs = a, b
    q_neg = r_neg = 0
    if signed_op:
        if a >> 31: a_abs = ((~a) + 1) & M32
        if b >> 31: b_abs = ((~b) + 1) & M32
        q_neg = (a >> 31) ^ (b >> 31)
        r_neg = a >> 31
    b_zero = (b == 0)
    is_rem = (funct3 >> 1) & 1
    rem_r, quo_r, cycles = 0, a_abs, 0
    for cnt in range(32):                          # 32 siklus keadaan D_RUN
        rem_sh = ((rem_r << 1) | (quo_r >> 31)) & ((1 << 33) - 1)
        if rem_sh >= b_abs:
            rem_r = (rem_sh - b_abs) & M32
            quo_r = ((quo_r << 1) | 1) & M32
        else:
            rem_r = rem_sh & M32
            quo_r = (quo_r << 1) & M32
        cycles += 1
    cycles += 1                                    # keadaan D_DONE
    q, r = quo_r, rem_r
    if q_neg: q = ((~quo_r) + 1) & M32
    if r_neg: r = ((~rem_r) + 1) & M32
    if b_zero: q, r = M32, a
    return (r if is_rem else q), cycles

# --- emulator kecil untuk memeriksa BIT instruksi di program uji ---------------
def run_program(prog):
    x = [0] * 32
    mem = {}
    pc = 0
    steps = 0
    while True:
        w = prog[pc // 4]; steps += 1
        opc, rd = w & 0x7F, (w >> 7) & 31
        f3, rs1, rs2, f7 = (w >> 12) & 7, (w >> 15) & 31, (w >> 20) & 31, w >> 25
        def wr(v):
            if rd: x[rd] = v & M32
        if opc == 0x37: wr(w & 0xFFFFF000)
        elif opc == 0x13 and f3 == 0:
            imm = (w >> 20) & 0xFFF; imm = imm - 4096 if imm & 0x800 else imm
            wr(x[rs1] + imm)
        elif opc == 0x33 and f7 == 0x00 and f3 == 0: wr(x[rs1] + x[rs2])
        elif opc == 0x33 and f7 == 0x01:
            op = f3
            wr(alu_mul(op, x[rs1], x[rs2]) if op < 4 else divider(op, x[rs1], x[rs2])[0])
        elif opc == 0x23 and f3 == 2:
            imm = ((w >> 25) << 5) | ((w >> 7) & 0x1F)
            mem[(x[rs1] + imm) & M32] = x[rs2]
        elif w == 0x73: return mem, steps
        else: raise RuntimeError("instruksi tak dikenal 0x%08X di pc=%d" % (w, pc))
        pc += 4

def main():
    bad = 0
    # 1. semua pasangan nilai uji
    for a in UNIT_VALUES:
        for b in UNIT_VALUES:
            for op in range(8):
                got = alu_mul(op, a, b) if op < 4 else divider(op, a, b)[0]
                if got != ref(op, a, b):
                    bad += 1
                    print("SALAH op=%d a=%08X b=%08X got=%08X exp=%08X" % (op, a, b, got, ref(op, a, b)))
    # 2. acak
    rnd = random.Random(2026)
    for _ in range(20000):
        a, b = rnd.getrandbits(32), rnd.getrandbits(32)
        if rnd.random() < 0.3: b &= 0xFF
        if rnd.random() < 0.1: b = 0
        op = rnd.randrange(8)
        got = alu_mul(op, a, b) if op < 4 else divider(op, a, b)[0]
        if got != ref(op, a, b):
            bad += 1; print("SALAH(acak) op=%d a=%08X b=%08X" % (op, a, b))
    # 3. latensi pembagi
    lat = {divider(4, 100, 7)[1], divider(5, 0xFFFFFFFF, 1)[1], divider(6, 5, 0)[1]}
    print("Siklus divider (RUN + DONE) :", lat, "-> S_DIV = 33 siklus, div/rem = 2 + 33 = 35 siklus")
    # 4. program inti
    prog, exp = build_core_program()
    mem, steps = run_program(prog)
    for i, e in enumerate(exp):
        if mem.get(4 * i) != e:
            bad += 1; print("SALAH program: word %d got=%s exp=%08X" % (i, mem.get(4 * i), e))
    print("Program inti: %d instruksi, %d hasil diperiksa" % (len(prog), len(exp)))
    print("HASIL: %s" % ("SEMUA BENAR" if bad == 0 else "%d KESALAHAN" % bad))
    return 1 if bad else 0

if __name__ == "__main__":
    sys.exit(main())
