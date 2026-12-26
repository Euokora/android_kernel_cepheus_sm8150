#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
#
# Verify that every undefined symbol of a module (.ko) is exported by the
# kernel build it was compiled against (out/Module.symvers).
#
# ACK 7.3 LTS ships an incomplete KMI symbol list (generic lists only, no
# partner lists), so the built kernel's export table is the loadability gate.
# Symbols that are exported by the build but absent from gki/aarch64/symbols
# are reported as a note, not a failure; see
# memory/blockers/ack73-kmi-symbol-list-gap.md.
#
# Usage: check_module_symbols.sh <module.ko> <Module.symvers> [kmi-symbols-dir]

set -eu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
	echo "usage: $0 <module.ko> <Module.symvers> [kmi-symbols-dir]" >&2
	exit 2
fi

ko="$1"
symvers="$2"
symdir="${3:-}"

for f in "$ko" "$symvers"; do
	if [ ! -f "$f" ]; then
		echo "symbol check: file not found: $f" >&2
		exit 1
	fi
done

if command -v llvm-nm >/dev/null 2>&1; then
	NM=llvm-nm
elif command -v nm >/dev/null 2>&1; then
	NM=nm
else
	echo "symbol check: neither llvm-nm nor nm is available" >&2
	exit 1
fi

tmp_dir="$(mktemp -d)"
trap 'rm -rf "$tmp_dir"' EXIT

# Module.symvers format: <crc>\t<symbol>\t<module>\t<export type>
awk 'NF >= 2 { print $2 }' "$symvers" | sort -u > "$tmp_dir/exported"
"$NM" -u "$ko" | awk '{print $NF}' | sed '/^$/d' | sort -u > "$tmp_dir/undef"

total="$(wc -l < "$tmp_dir/undef")"
missing="$(comm -23 "$tmp_dir/undef" "$tmp_dir/exported" || true)"

if [ -n "$missing" ]; then
	echo "Symbol check FAILED for $ko: undefined symbols not exported by this kernel build:"
	echo "$missing" | while IFS= read -r sym; do
		echo "  $sym"
	done
	exit 1
fi

echo "Symbol check OK for $ko: $total undefined symbol(s), all exported by the built kernel"

if [ -n "$symdir" ] && [ -d "$symdir" ]; then
	cat "$symdir"/* | sed 's/^[[:space:]]*//; s/[[:space:]]*$//' | sed '/^$/d' | sort -u > "$tmp_dir/kmi"
	outside="$(comm -23 "$tmp_dir/undef" "$tmp_dir/kmi" || true)"
	if [ -n "$outside" ]; then
		count="$(printf '%s\n' "$outside" | wc -l)"
		echo "  note: $count symbol(s) outside the ACK 7.3 KMI lists (exported by this build; known 7.3 list gap):"
		printf '%s\n' "$outside" | while IFS= read -r sym; do
			echo "    $sym"
		done
	fi
fi
