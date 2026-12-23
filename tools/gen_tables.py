#!/usr/bin/env python3
"""Writes the Unicode tables in pocketregex.h (between the two "generated" lines)

    tools/gen_tables.py [folder]

folder: where UnicodeData.txt, Scripts.txt, CaseFolding.txt and
PropertyValueAliases.txt are (by default: build/ucd - downloaded, if missing)
"""
import os, re, sys, urllib.request

VERSION = "16.0.0"
here = os.path.dirname(os.path.abspath(__file__))
folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "build", "ucd")

def lines(name):
    path = os.path.join(folder, name)
    if not os.path.exists(path):
        os.makedirs(folder, exist_ok=True)
        urllib.request.urlretrieve(f"https://www.unicode.org/Public/{VERSION}/ucd/{name}", path)
    for line in open(path, encoding="utf-8"):
        line = line.split("#")[0].strip()
        if line: yield [f.strip() for f in line.split(";")]

TOP = 0x110000
CATEGORIES = "Cc Cf Cn Co Cs Ll Lm Lo Lt Lu Mc Me Mn Nd Nl No Pc Pd Pe Pf Pi Po Ps Sc Sk Sm So Zl Zp Zs".split()

category = ["Cn"] * TOP
first = None
for f in lines("UnicodeData.txt"):
    c = int(f[0], 16)
    if f[1].endswith("First>"): first = c; continue
    for x in range(first if first is not None else c, c + 1): category[x] = f[2]
    first = None

script = ["Unknown"] * TOP
for rng, name in lines("Scripts.txt"):
    a, _, b = rng.partition("..")
    for x in range(int(a, 16), int(b or a, 16) + 1): script[x] = name
SCRIPTS = sorted(set(script))
short = {f[2]: f[1] for f in lines("PropertyValueAliases.txt") if f[0] == "sc"}
extra = {f[2]: f[3] for f in lines("PropertyValueAliases.txt") if f[0] == "sc" and len(f) > 3}

def starts(values, order):
    out, last = [], None
    for c, v in enumerate(values):
        if v != last: out.append(c << 8 | order[v]); last = v
    return out

# case: which characters are the same one, without it
fold = {}
for f in lines("CaseFolding.txt"):
    if f[1] in "CS": fold[int(f[0], 16)] = int(f[2], 16)
orbits = {}
for c, to in fold.items(): orbits.setdefault(to, {to}).add(c)
pairs, sets = [], []
for o in orbits.values():
    o = sorted(o)
    if len(o) == 2: pairs += [(o[0], o[1] - o[0]), (o[1], o[0] - o[1])]
    else: sets.append(o + [0] * (4 - len(o)))
pairs.sort(); sets.sort()
runs = []                       # from, to, step (0: Aa Bb Cc...), how far the other one is
for c, by in pairs:
    if runs and runs[-1][2] == 0 and c == runs[-1][1] + 1 and by == (1 if (c - runs[-1][0]) % 2 == 0 else -1):
        runs[-1][1] = c
        continue
    if runs and by == -1 and runs[-1][:2] == [c - 1, c - 1] and runs[-1][3] == 1:
        runs[-1][1:] = [c, 0, 1]
        continue
    if runs and runs[-1][2]:
        r = runs[-1]
        step = c - r[1]
        if by == r[3] and step <= 2 and (step == r[2] or r[0] == r[1]):
            r[1], r[2] = c, step
            continue
    runs.append([c, c, 1, by])

def array(kind, name, items, per):
    items = list(items)
    s = f"static const {kind} {name}[{len(items)}] = {{\n"
    for i in range(0, len(items), per): s += "    " + ",".join(items[i:i + per]) + ",\n"
    return s + "};\n"

text = f"/* Unicode {VERSION}: each one, where it starts << 8 | what it is, from there on */\n"
text += array("uint32_t", "pr_categories", (hex(x) for x in starts(category, {c: i for i, c in enumerate(CATEGORIES)})), 10)
text += array("char", "pr_category_names", (f'"{c}"' for c in CATEGORIES), 15).replace("[30]", "[30][3]")
text += "#ifndef PR_NO_SCRIPTS\n"
text += array("uint32_t", "pr_scripts", (hex(x) for x in starts(script, {s: i for i, s in enumerate(SCRIPTS)})), 10)
names = [s + "|" + short.get(s, "") + ("|" + extra[s] if s in extra else "") for s in SCRIPTS]
text += array("char *const", "pr_script_names", (f'"{n}"' for n in names), 4)
text += "#endif\n"
text += "/* the other case: from, to, step (0: Aa Bb Cc...), how far it is */\n"
text += array("int32_t", "pr_cases", ("{" + ",".join(map(str, r)) + "}" for r in runs), 6).replace(f"[{len(runs)}]", f"[{len(runs)}][4]")
text += "/* ...& those with more than one */\n"
text += array("uint32_t", "pr_case_sets", ("{" + ",".join(map(str, r)) + "}" for r in sets), 5).replace(f"[{len(sets)}]", f"[{len(sets)}][4]")

path = os.path.join(here, "..", "pocketregex.h")
header = open(path, encoding="utf-8").read()
header, n = re.subn(r"(/\* >>> generated.*?\*/\n).*?(/\* <<< generated \*/)", lambda m: m[1] + text + m[2], header, flags=re.S)
assert n == 1, "where do they go?"
open(path, "w", encoding="utf-8").write(header)
print(f"{len(starts(category, {c: i for i, c in enumerate(CATEGORIES)}))} category runs, {len(SCRIPTS)} scripts, {len(runs)} case runs, {len(sets)} case sets")
