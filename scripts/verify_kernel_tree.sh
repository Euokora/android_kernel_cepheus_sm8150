#!/bin/sh
# Verify the integrity of the ack-7.3/ kernel working tree.
#
# This is the baseline-migration gate required by project.md (rule 11): it only checks
# that the ACK 7.3 LTS tree is present and intact. It must never
# modify anything and must never try to fetch or repair the tree itself.
#
# Usage: scripts/verify_kernel_tree.sh
# Exit code: 0 when every check passes, 1 otherwise.

set -u

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
KDIR="$PROJECT_ROOT/ack-7.3"

FAIL=0

pass() {
	printf '[PASS] %s\n' "$1"
}

fail() {
	printf '[FAIL] %s\n' "$1"
	FAIL=1
}

if [ ! -d "$KDIR" ]; then
	fail "ack-7.3/ directory missing: $KDIR"
	exit 1
fi

echo "== kernel tree: $KDIR"

# 1. Top-level directories of a Linux 7.3 tree must all exist.
TOP_DIRS="arch block certs crypto Documentation drivers fs include init io_uring ipc kernel lib mm net rust samples scripts security sound tools usr virt"
MISSING_DIRS=""
for d in $TOP_DIRS; do
	if [ ! -d "$KDIR/$d" ]; then
		MISSING_DIRS="$MISSING_DIRS $d"
	fi
done
if [ -z "$MISSING_DIRS" ]; then
	pass "all top-level directories present"
else
	fail "missing top-level directories:$MISSING_DIRS"
fi

# 2. Top-level files that make the tree buildable.
MISSING_FILES=""
for f in Makefile Kbuild Kconfig COPYING CREDITS MAINTAINERS README; do
	if [ ! -f "$KDIR/$f" ]; then
		MISSING_FILES="$MISSING_FILES $f"
	fi
done
if [ -z "$MISSING_FILES" ]; then
	pass "all top-level files present"
else
	fail "missing top-level files:$MISSING_FILES"
fi

# 3. Kernel version must be 7.3.x.
if [ -f "$KDIR/Makefile" ]; then
	KVER=$(sed -n 's/^VERSION = //p' "$KDIR/Makefile" | head -n 1)
	KPATCH=$(sed -n 's/^PATCHLEVEL = //p' "$KDIR/Makefile" | head -n 1)
	KSUB=$(sed -n 's/^SUBLEVEL = //p' "$KDIR/Makefile" | head -n 1)
	if [ "$KVER" = "7" ] && [ "$KPATCH" = "3" ]; then
		pass "kernel Makefile version is ${KVER}.${KPATCH}.${KSUB:-0}"
	else
		fail "kernel Makefile version is ${KVER:-?}.${KPATCH:-?}.${KSUB:-?}, expected 7.3.x"
	fi
else
	fail "cannot read kernel Makefile version"
fi

# 4. File count must be greater than 70000 (excluding .git metadata).
FILE_COUNT=$(find "$KDIR" -path "$KDIR/.git" -prune -o -type f -print 2>/dev/null | wc -l | tr -d ' ')
if [ "${FILE_COUNT:-0}" -gt 70000 ]; then
	pass "file count = $FILE_COUNT (> 70000)"
else
	fail "file count = ${FILE_COUNT:-0}, expected > 70000"
fi

# 5. Key SM8150 sources that this project depends on.
KEY_FILES="
arch/arm64/boot/dts/qcom/sm8150.dtsi
drivers/clk/qcom/gcc-sm8150.c
drivers/pinctrl/qcom/pinctrl-sm8150.c
"
MISSING_KEY=""
for f in $KEY_FILES; do
	if [ ! -f "$KDIR/$f" ]; then
		MISSING_KEY="$MISSING_KEY $f"
	fi
done
if [ -z "$MISSING_KEY" ]; then
	pass "key SM8150 sources present (sm8150.dtsi, gcc-sm8150.c, pinctrl-sm8150.c)"
else
	fail "missing key SM8150 sources:$MISSING_KEY"
fi

# 6. Baseline tracking: ack-7.3 is either its own git clone, or it is
#    tracked by the project root repository (single-repo layout, chosen
#    2026-12-19). The baseline commit hash is recorded in
#    memory/discoveries/kernel-baseline.md in both cases.
if [ -d "$KDIR/.git" ]; then
	pass "ack-7.3/.git present"
	if git -C "$KDIR" rev-parse --git-dir >/dev/null 2>&1; then
		HEAD_SHA=$(git -C "$KDIR" rev-parse HEAD 2>/dev/null || echo "unknown")
		SHALLOW=$(git -C "$KDIR" rev-parse --is-shallow-repository 2>/dev/null || echo "unknown")
		echo "       HEAD=$HEAD_SHA shallow=$SHALLOW"
	else
		fail "ack-7.3/.git is not a readable git repository"
	fi
elif git -C "$PROJECT_ROOT" ls-files --error-unmatch ack-7.3/Makefile >/dev/null 2>&1; then
	ROOT_SHA=$(git -C "$PROJECT_ROOT" rev-parse --short=12 HEAD 2>/dev/null || echo "uncommitted")
	pass "ack-7.3 tracked by the project root repository (HEAD=$ROOT_SHA)"
else
	fail "ack-7.3 neither has its own .git nor is tracked by the project root repository"
fi

# 7. Clean ACK baseline: BakaSU is an out-of-tree LKM under third_party/bakasu,
#    never vendored into the ACK tree or wired into its Kconfig/Makefile.
if [ -e "$KDIR/drivers/kernelsu" ]; then
	fail "ack-7.3/drivers/kernelsu exists; BakaSU must stay out-of-tree"
elif grep -qs "kernelsu" "$KDIR/drivers/Kconfig" "$KDIR/drivers/Makefile"; then
	fail "ack-7.3 drivers Kconfig/Makefile still reference kernelsu"
elif [ ! -f "$PROJECT_ROOT/third_party/bakasu/Kbuild" ]; then
	fail "third_party/bakasu/Kbuild missing (out-of-tree BakaSU source)"
else
	pass "ACK tree clean: BakaSU out-of-tree at third_party/bakasu"
fi

if [ "$FAIL" -eq 0 ]; then
	echo "== RESULT: PASS"
else
	echo "== RESULT: FAIL"
fi
exit "$FAIL"
