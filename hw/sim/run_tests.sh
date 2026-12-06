#!/bin/sh
# =============================================================================
# run_tests.sh -- menjalankan seluruh testbench hardware (butuh GHDL)
#
#   sh hw/sim/run_tests.sh          dari folder repositori (MSYS2 UCRT64 / Linux)
#   GHDL=/jalur/ghdl sh hw/sim/run_tests.sh
#
# Urutan: (0) model Python, (1) tb_alu_m, (2) tb_divider, (3) tb_timer (timer MMIO),
#         (4) tb_core_m dengan ENABLE_M=true, (5) tb_core_m dengan ENABLE_M=false.
# Setiap testbench mencetak "LULUS" atau berhenti dengan pesan "GAGAL".
# =============================================================================
set -e
GHDL=${GHDL:-ghdl}
PYTHON=${PYTHON:-python3}
HW=$(cd "$(dirname "$0")/.." && pwd)
OUT="$HW/../build/hwtest"
STD="--std=93c"

mkdir -p "$OUT"

echo "== 0. Model Python (algoritma ALU dan divider) =="
$PYTHON "$HW/sim/gen_m_vectors.py"
$PYTHON "$HW/sim/check_model.py"

cd "$OUT"
echo "== Analisis sumber VHDL =="
$GHDL -a $STD "$HW/core/rv_pkg.vhd" "$HW/sim/tb_util_pkg.vhd" \
      "$HW/sim/m_vectors_pkg.vhd" "$HW/sim/core_m_prog_pkg.vhd" \
      "$HW/core/alu.vhd" "$HW/core/divider.vhd" "$HW/core/regfile.vhd" \
      "$HW/core/rv32i_core.vhd" "$HW/periph/timer_mmio.vhd" \
      "$HW/sim/tb_alu_m.vhd" "$HW/sim/tb_divider.vhd" \
      "$HW/sim/tb_timer.vhd" "$HW/sim/tb_core_m.vhd"

run() {
  echo "== $1 =="
  $GHDL -e $STD "$2"
  $GHDL -r $STD "$2" --ieee-asserts=disable $3
}

run "1. ALU: mul, mulh, mulhsu, mulhu (+ regresi RV32I)" tb_alu_m
run "2. Pembagi: div, divu, rem, remu"                    tb_divider
run "3. Timer MMIO (mikrodetik)"                           tb_timer --stop-time=6us
run "4. Inti RV32IM lengkap (ENABLE_M = true)"            tb_core_m
run "5. Inti RV32I murni (ENABLE_M = false)"              tb_core_m -gENABLE_M=false

echo ""
echo "SEMUA TESTBENCH LULUS"
