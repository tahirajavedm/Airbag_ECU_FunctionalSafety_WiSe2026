#!/bin/sh
# Role 8 test run (TST v0.1). Needs g++, gcovr (pip install gcovr),
# clang++ / llvm-cov 18 or newer with the profile runtime (for Role 6 MC/DC).
# 1. System and integration tests TC-01 to TC-24 with coverage
# 2. Regression: Role 6 and Role 7 module tests with coverage (TC-25)
set -e
cd "$(dirname "$0")"
ROOT=../..
IN=$ROOT/06_software_inputs
OUT=$ROOT/07_software_outputs
FW7=$OUT/firmware/AirbagECU_Out
FW6=$IN/firmware/AirbagECU_In
SRC7="$FW7/out_app.cpp $FW7/mode_manager.cpp $FW7/fault_manager.cpp $FW7/output_driver.cpp \
      $FW7/output_readback.cpp $FW7/watchdog_handler.cpp $FW7/can_comm.cpp"
B=build
rm -rf $B && mkdir -p $B/sys $B/r6 $B/r7 results/evidence

echo "== 1 System and integration tests (TC-01 to TC-24)"
g++ -std=c++11 -O0 -g --coverage -Wall -Wextra -DROLE6_HOST_TEST -DAFS_LAB_DEMO=1 \
    -I$FW6 -I$IN/tests -I$FW7 -I$OUT/tests -o $B/sys/system_test \
    system_test.cpp $FW6/Role6Output.cpp $SRC7
./$B/sys/system_test results | tee results/system_test_console.txt | tail -1
G="gcovr --exclude-throw-branches --exclude-unreachable-branches --root $ROOT"
$G --filter "$FW7/.*" --filter "$FW6/.*" --txt-metric branch --txt results/system_coverage_branches.txt $B/sys
$G --filter "$FW7/.*" --filter "$FW6/.*" --txt-metric line --txt results/system_coverage_lines.txt $B/sys

echo "== 2a Role 7 module tests MT-07-01 to MT-07-50 (TC-22, TC-25)"
g++ -std=c++11 -O0 -g --coverage -Wall -Wextra -I$FW7 -DAFS_LAB_DEMO=1 -o $B/r7/t $OUT/tests/test_out.cpp $SRC7
( cd $B/r7 && ./t ) > results/role7_module_console.txt   # report files stay in build/
tail -1 results/role7_module_console.txt
$G --filter "$FW7/.*" --txt-metric line   --txt results/role7_coverage_lines.txt    $B/r7
$G --filter "$FW7/.*" --txt-metric branch --txt results/role7_coverage_branches.txt $B/r7

echo "== 2b Role 6 module, adapter and combined tests (TC-22, TC-25)"
for n in unit:tests.cpp adapter:interface_test.cpp combined:integration.cpp; do
  printf '#define main %s_tests\n#include "%s"\n' "${n%%:*}" "$(cd $IN/tests && pwd)/${n##*:}" > $B/r6/${n%%:*}.cpp
done
printf 'int unit_tests(); int adapter_tests(); int combined_tests();\nint main(){return unit_tests() || adapter_tests() || combined_tests();}\n' > $B/r6/main.cpp
clang++ -std=c++11 -O0 -DROLE6_HOST_TEST -I$FW6 -I$IN/tests -I$FW7 -I$OUT/tests \
    -fprofile-instr-generate -fcoverage-mapping -fcoverage-mcdc \
    $B/r6/unit.cpp $B/r6/adapter.cpp $B/r6/combined.cpp $B/r6/main.cpp $FW6/Role6Output.cpp $SRC7 -o $B/r6/verify
LLVM_PROFILE_FILE=$B/r6/v.profraw ./$B/r6/verify > results/role6_module_console.txt
grep -c PASS results/role6_module_console.txt
llvm-profdata merge -sparse $B/r6/v.profraw -o $B/r6/v.profdata
( cd $FW6 && llvm-cov report -show-mcdc-summary "$OLDPWD/$B/r6/verify" -instr-profile="$OLDPWD/$B/r6/v.profdata" \
    -sources Inputs.h DueInputs.h Role6Output.cpp ) > results/role6_coverage.txt
tail -1 results/role6_coverage.txt
