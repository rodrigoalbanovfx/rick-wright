#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Rodrigo Albano
"""Rick Wright - the factory bank: firmware/bank/factory.txt -> firmware/gen/rw_bank.h (committed; a build does not
need to run this).

factory.txt is the bank as it is edited: a program is a line `[number] NAME`, lines of notes (`#`), and one line per
value that is not INIT's (the table's start value, rw_params.h): the value's name as in the enum without SP_, then
the stored number or, for a choice, its name as the panel shows it. The header this writes holds every program in
full, SOUND_BYTES each, ready to copy."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def params():
    """rw_params.h read for the bank: the value names in order, each one's (max, start, choice names or None),
    the engines' own three, the sizes"""
    src = (ROOT / "firmware" / "src" / "rw_params.h").read_text()
    plain = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    env = {}
    for body in re.findall(r"enum\s*\{(.*?)\}", plain, flags=re.S):
        v = 0
        for item in body.split(","):
            item = item.strip()
            if not item: continue
            env[item] = v; v += 1
    for k, e in re.findall(r"#define (\w+) (\d+)u", plain): env[k] = int(e)
    lists = {k: re.findall(r'"([^"]*)"', b) for k, b in re.findall(r"static const char \*const (\w+)\[[^\]]*\] = \{(.*?)\};", plain, flags=re.S)}
    order = sorted((v, k[3:]) for k, v in env.items() if k.startswith("SP_") and v < env["NSP"] and k not in ("SP_FX_FIRST",))
    names = [k for _, k in order]

    def row(a):
        f = [x.strip() for x in a.split(",")]
        return (eval(f[1], {}, env), eval(f[2], {}, env), lists.get(f[6]))
    table = {k: row(a) for k, a in re.findall(r"\[SP_(\w+)\] = \{([^}]*)\}", plain)}
    eng = {}
    for e, body in re.findall(r"\[(EG_\w+)\] = \{((?:\{[^}]*\},?\s*)+)\}", plain):
        eng[env[e]] = [row(a) for a in re.findall(r"\{([^}]*)\}", body)]
    return names, table, eng, lists["ENGINE_NAME"], env


def read(path, names, table, eng, engines, env):
    progs, cur = [], None
    for n, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        line = line.rstrip()
        if not line or line.startswith("#"): continue
        m = re.match(r"\[(\d+)\] (.+)$", line)
        if m:
            cur = dict(name=m.group(2), v={k: table[k][1] for k in names}, set=set())
            if int(m.group(1)) != len(progs) + 1: sys.exit(f"{path}:{n}: program {m.group(1)} out of order")
            if len(cur["name"]) > 10: sys.exit(f"{path}:{n}: the name is longer than 10")
            progs.append(cur)
            continue
        key, _, val = line.partition(" ")
        if cur is None or key not in table: sys.exit(f"{path}:{n}: what is {key}?")
        e = cur["v"]["ENGINE"]
        mx, _, choices = eng[e][int(key[1]) - 1] if key in ("E1", "E2", "E3") else table[key]
        val = val.strip()
        v = choices.index(val) if choices and val in choices else int(val) if val.isdigit() else None
        if v is None or v > mx: sys.exit(f"{path}:{n}: {key} cannot be {val}")
        cur["v"][key] = v
        cur["set"].add(key)
        if key == "ENGINE":                      # the engine's own three start where that engine starts them
            for i in range(3): cur["v"]["E%d" % (i + 1)] = eng[v][i][1]
            if engines[v] == "STRINGS":          # (0.12) and what STRINGS reads of the common values (rw_params.h STR_START_*)
                for k, s in env.items():
                    if k.startswith("STR_START_"): cur["v"][k[10:]] = s
    return progs


def main(src, dst):
    names, table, eng, engines, env = params()
    progs = read(src, names, table, eng, engines, env)
    if len(progs) != env["NFACT"]: sys.exit(f"{src}: {len(progs)} programs, the firmware wants {env['NFACT']}")
    size, nsp = env["SOUND_BYTES"], env["NSP"]
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */", "/* Copyright (C) 2026 Rodrigo Albano */",
           "/* Rick Wright: the factory bank, written by tools/rw_bank.py from firmware/bank/factory.txt - change that, not this */",
           "#pragma once", "#include <stdint.h>", f"static const uint8_t RW_BANK[{len(progs)}][{size}] = {{"]
    for i, p in enumerate(progs):
        b = [p["v"][k] for k in names] + [ord(c) for c in p["name"].ljust(10)]
        b += [0] * (size - len(b))
        assert len(b) == size and len(names) == nsp
        out.append("    {" + ",".join(str(x) for x in b) + "},   /* %d %s */" % (i + 1, p["name"]))
    out.append("};")
    Path(dst).write_text("\n".join(out) + "\n")
    print("bank:", dst, "-", len(progs), "programs")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ROOT / "firmware" / "bank" / "factory.txt",
         sys.argv[2] if len(sys.argv) > 2 else ROOT / "firmware" / "gen" / "rw_bank.h")
