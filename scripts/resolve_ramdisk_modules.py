#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Resolve the dependency closure of in-tree modules to stage in boot ramdisk.

Usage: resolve_ramdisk_modules.py <out-dir> <Module.symvers> <dest-dir> <entry>...

The script scans every built .ko under <out-dir>, derives module-to-module
dependencies from the built kernel's Module.symvers (export provider) and each
module's undefined symbols (llvm-nm/nm -u), then emits a post-order dependency
list for the requested entry modules into <dest-dir>/cepheus-modules.load and
copies the closure .ko files into <dest-dir>.
"""

import os
import shutil
import subprocess
import sys


def die(msg):
    print("resolve_ramdisk_modules: " + msg, file=sys.stderr)
    raise SystemExit(1)


def normalize(name):
    return name.replace("-", "_")


def find_nm():
    for cand in ("llvm-nm", "nm"):
        path = shutil.which(cand)
        if path:
            return path
    die("neither llvm-nm nor nm found in PATH")


def read_symvers(path):
    providers = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            fields = line.split()
            if len(fields) < 4:
                continue
            sym, module = fields[1], normalize(fields[2])
            if module == "vmlinux":
                continue
            providers.setdefault(sym, set()).add(module)
    return providers


def undefined_symbols(nm, ko):
    proc = subprocess.run([nm, "-u", ko], stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True)
    if proc.returncode != 0:
        die("nm failed for %s: %s" % (ko, proc.stderr.strip()))
    syms = set()
    for line in proc.stdout.splitlines():
        line = line.strip()
        if line:
            syms.add(line.split()[-1])
    return syms


def main():
    if len(sys.argv) < 5:
        die("usage: %s <out-dir> <Module.symvers> <dest-dir> <entry>..." %
            sys.argv[0])
    out_dir, symvers_path, dest_dir = sys.argv[1], sys.argv[2], sys.argv[3]
    entries = sys.argv[4:]

    if not os.path.isfile(symvers_path):
        die("Module.symvers not found: %s" % symvers_path)
    nm = find_nm()
    providers = read_symvers(symvers_path)

    ko_by_mod = {}
    for root, _dirs, files in os.walk(out_dir):
        for fn in files:
            if not fn.endswith(".ko"):
                continue
            path = os.path.join(root, fn)
            mod = normalize(fn[:-3])
            ko_by_mod[mod] = (fn, path)
    if not ko_by_mod:
        die("no .ko files found under %s" % out_dir)

    base_by_mod = {mod: os.path.basename(path)
                   for mod, (_fn, path) in ko_by_mod.items()}

    deps = {}
    for mod, (_fn, path) in ko_by_mod.items():
        dep_mods = set()
        for sym in undefined_symbols(nm, path):
            for prov in providers.get(sym, ()):
                if prov != mod and prov in ko_by_mod:
                    dep_mods.add(prov)
        deps[mod] = sorted(dep_mods)

    order = []
    seen = set()
    visiting = set()

    def add(mod):
        if mod in seen:
            return
        if mod in visiting:
            die("dependency cycle at %s" % mod)
        if mod not in ko_by_mod:
            die("module %s not built" % mod)
        visiting.add(mod)
        for dep in deps[mod]:
            add(dep)
        visiting.discard(mod)
        seen.add(mod)
        order.append(mod)

    entry_mods = []
    for e in entries:
        norm = normalize(e)
        if norm not in ko_by_mod:
            die("entry module %s not found (built: %s)" % (e, " ".join(sorted(ko_by_mod))))
        entry_mods.append(norm)
        add(norm)

    os.makedirs(dest_dir, exist_ok=True)
    for fn in os.listdir(dest_dir):
        if fn.endswith(".ko") or fn == "cepheus-modules.load":
            os.remove(os.path.join(dest_dir, fn))
    order_names = []
    for mod in order:
        fn = base_by_mod[mod]
        order_names.append(fn)
        shutil.copy2(ko_by_mod[mod][1], os.path.join(dest_dir, fn))
    with open(os.path.join(dest_dir, "cepheus-modules.load"), "w",
              encoding="utf-8") as f:
        for fn in order_names:
            f.write(fn + "\n")

    print("module count: %d" % len(order_names))
    for fn in order_names:
        print("  " + fn)


if __name__ == "__main__":
    main()
