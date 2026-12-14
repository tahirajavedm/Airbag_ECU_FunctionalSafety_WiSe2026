#!/bin/sh
# Role 7 module tests (MT-07-xx) with statement and branch coverage.
# Needs g++ and gcovr (pip install gcovr). Runs two builds:
#   lab demo (fire pulse 1000 ms) and target (fire pulse 5 ms).
set -e
cd "$(dirname "$0")"
SRC=../firmware/AirbagECU_Out
FILES="$SRC/out_app.cpp $SRC/mode_manager.cpp $SRC/fault_manager.cpp $SRC/output_driver.cpp \
       $SRC/output_readback.cpp $SRC/watchdog_handler.cpp $SRC/can_comm.cpp"
mkdir -p results build_target build_demo
rm -f build_*/*.gcda build_*/*.gcno

g++ -std=c++11 -O0 -Wall -Wextra -I$SRC -DAFS_LAB_DEMO=0 -o build_target/t test_out.cpp $FILES
./build_target/t > results/module_test_console_target.txt
tail -1 results/module_test_console_target.txt
cp results/module_test_report.md results/module_test_report_target.md

g++ -std=c++11 -O0 -g --coverage -Wall -Wextra -I$SRC -DAFS_LAB_DEMO=1 -o build_demo/t test_out.cpp $FILES
./build_demo/t | tee results/module_test_console.txt | tail -1
cat coverage_gaps.md >> results/module_test_report.md

G="gcovr --exclude-throw-branches --exclude-unreachable-branches --root .. --filter $SRC/.*\.(cpp|h)"
$G --txt-metric line   --txt results/coverage_lines.txt    build_demo
$G --txt-metric branch --txt results/coverage_branches.txt build_demo
$G --html-details results/coverage.html build_demo
grep TOTAL results/coverage_lines.txt results/coverage_branches.txt
