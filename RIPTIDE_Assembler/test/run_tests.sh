#!/bin/sh
# Regression tests for 8xasm.
#
# Usage: run_tests.sh [-update]
#   -update     Rewrite the expected .mif files from the current assembler output.
#               Expected error files (.err) are never rewritten.
# Environment:
#   ASM=<path>  Assembler to test (default: ../bin/8xasm relative to this script).
#   VALGRIND=1  Run every test under valgrind and fail on memory errors (and leaks for passing runs).
TEST_DIR=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$TEST_DIR/../.." && pwd)
ASM=${ASM:-$TEST_DIR/../bin/8xasm}
UPDATE=0
[ "$1" = "-update" ] && UPDATE=1
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
PASS=0
FAIL=0
SKIP=0

if [ ! -x "$ASM" ]; then
	echo "Assembler not found: $ASM (run make first)"
	exit 1
fi

pass() { PASS=$((PASS + 1)); echo "PASS $1"; }
skip() { SKIP=$((SKIP + 1)); echo "SKIP $1 ($2)"; }
fail()
{
	FAIL=$((FAIL + 1))
	echo "FAIL $1 ($2)"
	sed 's/^/    | /' "$TMP/$1.log" | head -n 20
}

# assemble <name> <work dir> <source> <expect error 0/1>
# Runs the assembler in <work dir> (INCLUDE files are opened relative to it), output goes to $TMP/<name>.mif.
assemble()
{
	if [ "${VALGRIND:-0}" = "1" ]; then
		if [ "$4" = "1" ]; then
			RUNNER="valgrind -q --error-exitcode=99"
		else
			RUNNER="valgrind -q --leak-check=full --error-exitcode=99"
		fi
	else
		RUNNER=""
	fi
	(cd "$2" && $RUNNER "$ASM" -asm "$3" -mif "$TMP/$1.mif") > "$TMP/$1.log" 2>&1
}

# check_output <name> <expected mif> <exit code>
check_output()
{
	if [ "$3" -ne 0 ]; then
		fail "$1" "exit code $3"
	elif [ "$UPDATE" = "1" ]; then
		cp "$TMP/$1.mif" "$2"
		pass "$1 (updated)"
	elif [ ! -f "$2" ]; then
		fail "$1" "missing expected output $2"
	elif cmp -s "$TMP/$1.mif" "$2"; then
		pass "$1"
	else
		diff "$2" "$TMP/$1.mif" | head -n 20 > "$TMP/$1.log"
		fail "$1" "output differs from $2"
	fi
}

# Full programs: <name> <work dir> <source>. The expected output is golden/<name>.mif.
run_program()
{
	if [ ! -f "$2/$3" ]; then
		skip "$1" "$2/$3 not found"
		return
	fi
	assemble "$1" "$2" "$3" 0
	check_output "$1" "$TEST_DIR/golden/$1.mif" $?
}

echo "== Programs"
run_program 8x300_test "$ROOT" examples/8x300_test.asm
run_program 8X-RIPTIDE_test "$ROOT" examples/8X-RIPTIDE_test.asm
run_program riptide_keyboard_test "$ROOT" examples/riptide_keyboard_test.asm
run_program riptide_math_test "$ROOT" examples/riptide_math_test.asm
run_program riptide_scheduler_test "$ROOT" examples/riptide_scheduler_test.asm
run_program RIPTIDE-II_VALIDATION "$ROOT" examples/RIPTIDE-II_VALIDATION.ASM
run_program macro_test "$TEST_DIR" macro_test.asm
run_program riptide_rom_programmer "$TEST_DIR" riptide_rom_programmer.asm
run_program riptide3_snake "$ROOT/../RIPTIDE-III/Software" riptide3_snake.asm
run_program riptide3_snake_test "$ROOT/../RIPTIDE-III/RIPTIDE-III_SDRAM" riptide3_snake_test.asm

# Small cases: cases/<name>.asm with either cases/<name>.mif (expected output) or
# cases/<name>.err (assembly must fail with exit code 1 and print the text in the .err file).
echo "== Cases"
for SRC in "$TEST_DIR"/cases/*.asm; do
	[ -f "$SRC" ] || continue
	NAME=$(basename "$SRC" .asm)
	ERR="$TEST_DIR/cases/$NAME.err"
	if [ -f "$ERR" ]; then
		assemble "$NAME" "$TEST_DIR/cases" "$NAME.asm" 1
		RC=$?
		if [ "$RC" -ne 1 ]; then
			fail "$NAME" "expected exit code 1, got $RC"
		elif ! grep -qF -- "$(cat "$ERR")" "$TMP/$NAME.log"; then
			fail "$NAME" "expected message not found: $(cat "$ERR")"
		else
			pass "$NAME"
		fi
	else
		assemble "$NAME" "$TEST_DIR/cases" "$NAME.asm" 0
		check_output "$NAME" "$TEST_DIR/cases/$NAME.mif" $?
	fi
done

echo "== $PASS passed, $FAIL failed, $SKIP skipped"
[ "$FAIL" -eq 0 ]
