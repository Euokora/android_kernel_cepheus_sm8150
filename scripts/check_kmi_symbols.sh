#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
#
# Verify that every undefined symbol of a vendor module (.ko) is present in
# the ACK KMI symbol list (gki/aarch64/symbols/*).  Rule 6: vendor modules may
# only use KMI symbols; the symbol lists themselves must never be modified.
#
# Usage: check_kmi_symbols.sh <module.ko> <kmi-symbols-dir>

set -eu

if [ "$#" -ne 2 ]; then
	echo "usage: $0 <module.ko> <kmi-symbols-dir>" >&2
	exit 2
fi

ko="$1"
symdir="$2"

if [ ! -f "$ko" ]; then
	echo "KMI check: module not found: $ko" >&2
	exit 1
fi
if [ ! -d "$symdir" ]; then
	echo "KMI check: symbols dir not found: $symdir" >&2
	exit 1
fi

if command -v llvm-nm >/dev/null 2>&1; then
	NM=llvm-nm
elif command -v nm >/dev/null 2>&1; then
	NM=nm
else
	echo "KMI check: neither llvm-nm nor nm is available" >&2
	exit 1
fi

tmp_kmi="$(mktemp)"
tmp_undef="$(mktemp)"
trap 'rm -f "$tmp_kmi" "$tmp_undef"' EXIT

# KMI files have one symbol per line with optional leading whitespace.
cat "$symdir"/* | sed 's/^[[:space:]]*//; s/[[:space:]]*$//' | sed '/^$/d' | sort -u > "$tmp_kmi"
"$NM" -u "$ko" | awk '{print $NF}' | sed 's/^U$//' | sed '/^$/d' | sort -u > "$tmp_undef"

total="$(wc -l < "$tmp_undef")"
missing="$(comm -23 "$tmp_undef" "$tmp_kmi" || true)"

if [ -n "$missing" ]; then
	echo "KMI check FAILED for $ko:"
	echo "$missing" | while IFS= read -r sym; do
		echo "  non-KMI undefined symbol: $sym"
	done
	exit 1
fi

echo "KMI check OK for $ko: $total undefined symbol(s), all in KMI list"
