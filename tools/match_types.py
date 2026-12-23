#!/usr/bin/env python3
"""List declarations in a source file whose types look wrong.

A wrong type (u8 for s8, s16 for s32, a byte array for a struct) often looks
like a register or scheduling problem that no rewriting can fix. Check these
before any register work.

    python tools/match_types.py [UNIT]

    UNIT   objdiff unit name, source path, or part of either.
           Default: a summary of every unfinished unit, most findings first.

For a unit it prints:

  conflicts   variables and functions the file uses, whose type here (or in a
              header it includes) differs from the type in another file.
              `sign/width` conflicts come first and `int/s32` mix-ups last.
              Not listed: names another file declares only as raw bytes or
              `void*` when the type here is already more specific. `definition` marks the file
              that defines the symbol, `Matching` a file that is finished; those
              two are the best evidence, but not proof. A matching file that
              never reads a value can declare it wrongly.
  raw reads   reads through a cast or a literal offset, such as `(s8)p[0x252]`
              or `*(u16*)(obj + 0x162)`, with the named fields that other
              structs have at that offset. Same offset does not mean same
              struct, so check that the pointer is the same kind of object.

It only reads text: it does not expand macros or follow typedefs, so it can
miss conflicts and list harmless ones.
"""

import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# Offsets below this are in so many structs that listing fields is noise.
MIN_FIELD_OFFSET = 0x60
MAX_FIELDS = 4
# Spellings of the same type. s32 is `long` and int is `int`: MWCC can treat them differently.
SAME = {"BOOL": "int", "signed int": "int", "unsigned int": "uint", "unsigned": "uint", "long": "s32",
        "signed long": "s32", "unsigned long": "u32", "short": "s16", "unsigned short": "u16",
        "signed char": "s8", "unsigned char": "u8", "float": "f32", "double": "f64"}
SCALARS = {"s8", "u8", "s16", "u16", "s32", "u32", "s64", "u64", "int", "uint", "f32", "f64", "char", "bool"}
RANKS = ["  [sign/width]", "", "  [int/s32]"]
KEYWORDS = {"return", "else", "goto", "case", "typedef", "struct", "union", "enum", "if", "while", "for", "do",
            "switch", "sizeof", "break", "continue", "asm"}

OBJECT = re.compile(
    r"^(?P<store>(?:(?:extern|static|const|volatile)\s+)*)(?P<type>(?:(?:struct|union|enum|unsigned|signed)\s+)?\w+)"
    r"(?P<ptr>(?:\s*\*)*)\s*\b(?P<name>\w+)(?P<dims>(?:\s*\[[^\]]*\])*)\s*(?P<end>=|;)", re.M)
FUNCTION = re.compile(
    r"^(?P<store>(?:(?:extern|static|inline)\s+)*)(?P<type>(?:const\s+)?(?:(?:struct|union|enum|unsigned|signed)\s+)?\w+)"
    r"(?P<ptr>(?:\s*\*)*)\s*\b(?P<name>\w+)\s*\((?P<args>[^()]*)\)\s*(?P<end>;|\{)", re.M)
FIELD = re.compile(r"/\*\s*(?:0x|\+0x)?([0-9A-Fa-f]{2,5})\s*\*/\s*((?:struct\s+|union\s+)?\w+[\s*]+)(\w+)\s*((?:\[[^\]]*\])*)\s*(?::\s*\d+)?;")
RAW_READS = [
    re.compile(r"\(\s*(?:s8|s16|s32)\s*\)\s*\(?\s*\w+(?:->\w+|\.\w+)*\[\s*(0x[0-9A-Fa-f]+)\s*\]"),
    re.compile(r"\*\s*\(\s*(?:const\s+)?\w+\s*\*+\s*\)\s*\(\s*[^;]*?\+\s*(0x[0-9A-Fa-f]+)\s*\)"),
    re.compile(r"\*\s*\(\s*(?:const\s+)?\w+\s*\*+\s*\)\s*&\s*\w+(?:->\w+|\.\w+)*\[\s*(0x[0-9A-Fa-f]+)\s*\]"),
]


def blank(match):
    """Drop a comment but keep its newlines, so line numbers stay right."""
    return "\n" * match.group(0).count("\n") or " "


def strip_comments(text):
    return re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", blank, text, flags=re.S))


def normal(type_, ptr=""):
    type_ = re.sub(r"\b(const|volatile|struct|union|enum|register)\b", " ", type_)
    stars = "*" * (type_.count("*") + ptr.count("*"))
    type_ = " ".join(type_.replace("*", " ").split())
    return SAME.get(type_, type_) + stars


def parameter(arg):
    """The type of one parameter, without its name."""
    arg = re.sub(r"\[[^\]]*\]", "*", arg)
    stars = "*" * arg.count("*")
    words = [w for w in re.sub(r"\b(const|struct|union|enum|register|volatile)\b|\*", " ", arg).split()]
    if len(words) > 1 and " ".join(words) not in SAME:
        words = words[:-1]
    return normal(" ".join(words)) + stars


class Declaration:
    def __init__(self, path, line, kind, shape, text, defines):
        self.path, self.line, self.kind, self.shape, self.text, self.defines = path, line, kind, shape, text, defines


def declarations(path, text):
    """{name: [Declaration]} for the file-scope objects and functions in a file."""
    text = re.sub(r"\bE\(\s*(\w+)\s*,\s*\w+\s*\)", r"\1", strip_comments(text))
    found = collections.defaultdict(list)
    for kind, pattern in (("variable", OBJECT), ("function", FUNCTION)):
        for m in pattern.finditer(text):
            # File-scope statics are private to their file, so they can't conflict.
            if m["type"].split()[0] in KEYWORDS - {"struct", "union", "enum"} or "static" in m["store"]:
                continue
            if m["name"] in KEYWORDS:
                continue
            base = normal(m["type"], m["ptr"])
            if kind == "variable":
                dims = re.findall(r"\[\s*([^\]]*?)\s*\]", m["dims"])
                # The outermost size doesn't change the code, the others do.
                shape = (base, tuple(dims[1:]), bool(dims))
                defines = "extern" not in m["store"]
            else:
                args = [a.strip() for a in m["args"].split(",") if a.strip()]
                shape = (base, tuple(parameter(a) for a in args if a != "void"), None)
                defines = m["end"] == "{"
            shown = " ".join(m.group(0).rstrip("={; \n").split())
            found[m["name"]].append(
                Declaration(path, text.count("\n", 0, m.start("type")) + 1, kind, shape, shown, defines))
    return found


def is_sign_or_width(a, b):
    """True if two declarations differ in a plain scalar type."""
    if a.kind != b.kind:
        return False
    pairs = [(a.shape[0], b.shape[0])]
    if a.kind == "function":
        if len(a.shape[1]) == len(b.shape[1]):
            pairs += zip(a.shape[1], b.shape[1])
    return any(same_size(x) != same_size(y) and x.rstrip("*") in SCALARS and y.rstrip("*") in SCALARS
               for x, y in pairs)


def same_size(type_):
    """int and long are the same size, though MWCC can still allocate them differently."""
    return re.sub(r"^int\b", "s32", re.sub(r"^uint\b", "u32", type_))


def is_int_spelling(a, b):
    """True if two declarations differ only in int against s32."""
    def shape(d):
        args = tuple(map(same_size, d.shape[1])) if d.kind == "function" else d.shape[1:]
        return d.kind, same_size(d.shape[0]), args
    return shape(a) == shape(b)


def is_raw(type_):
    return type_ in ("void*", "u8", "u8*", "char", "char*")


def is_vaguer(other, ours):
    """True if `other` only says less than `ours`: raw bytes or void* where ours has a real type."""
    if other.kind != ours.kind:
        return False
    if ours.kind == "variable":
        return is_raw(other.shape[0]) and not is_raw(ours.shape[0]) and ours.shape[0].rstrip("*") not in SCALARS
    if len(other.shape[1]) != len(ours.shape[1]):
        return False
    pairs = [(other.shape[0], ours.shape[0]), *zip(other.shape[1], ours.shape[1])]
    return all(same_size(x) == same_size(y) or (is_raw(x) and y.endswith("*")) for x, y in pairs)


class Project:
    def __init__(self):
        self.text, self.decls, self.by_name = {}, {}, collections.defaultdict(list)
        self.fields = collections.defaultdict(list)
        for folder in ("include", "src", "libs"):
            for path in sorted((ROOT / folder).rglob("*.[ch]")):
                rel = path.relative_to(ROOT).as_posix()
                text = path.read_text(errors="replace")
                self.text[rel] = text
                self.decls[rel] = declarations(rel, text)
                for name, found in self.decls[rel].items():
                    self.by_name[name] += found
                for offset, type_, name, dims in FIELD.findall(text):
                    if not re.match(r"_|pad|unk", name, re.I):
                        self.fields[int(offset, 16)].append((" ".join(type_.split()), name + dims, rel))
        self.finished, self.unfinished = self.units()

    @staticmethod
    def units():
        text = (ROOT / "objects.py").read_text()
        state = {"Matching": set(), "NonMatching": set()}
        for kind, name in re.findall(r'^\s*Object\(\s*(\w+)\s*,\s*"([^"]+)"', text, re.M):
            state["Matching" if kind == "Matching" else "NonMatching"].add("src/" + name)
        return state["Matching"], state["NonMatching"]

    def headers(self, path):
        names = re.findall(r'^\s*#include\s+"([^"]+)"', self.text[path], re.M)
        return ["include/" + n for n in names if "include/" + n in self.decls]

    def conflicts(self, path):
        """[(name, rank, ours, others)], where rank is an index into RANKS"""
        result, seen = [], set()
        used = set(re.findall(r"\b[A-Za-z_]\w*", strip_comments(self.text[path])))
        for where in [path] + self.headers(path):
            for name, found in self.decls[where].items():
                if name in seen or name not in used:
                    continue
                ours = found[0]
                others = [d for d in self.by_name[name]
                          if d.path != where and (d.kind, d.shape) != (ours.kind, ours.shape)
                          and not is_vaguer(d, ours)]
                if others:
                    seen.add(name)
                    rank = (0 if any(is_sign_or_width(ours, d) for d in others)
                            else 2 if all(is_int_spelling(ours, d) for d in others) else 1)
                    result.append((name, rank, ours, others))
        return sorted(result, key=lambda c: (c[1], c[0]))

    def raw_reads(self, path):
        """{offset: [(line, text)]}"""
        found = collections.defaultdict(list)
        for number, line in enumerate(strip_comments(self.text[path]).splitlines(), 1):
            spans = set()
            for pattern in RAW_READS:
                for m in pattern.finditer(line):
                    if m.start(1) not in spans:
                        spans.add(m.start(1))
                        found[int(m[1], 16)].append((number, m.group(0)))
        return found


def find_unit(project, query):
    sources = sorted(project.finished | project.unfinished)
    sources = [s for s in sources if s in project.decls]
    key = query.removesuffix(".c")
    tail = key.split("/", 1)[1] if key.split("/")[0] in ("main", "game", "menus", "debug", "src") and "/" in key else key
    exact = [s for s in sources if s.removeprefix("src/").removesuffix(".c") in (key, tail)]
    matches = exact or [s for s in sources if query in s]
    if not matches:
        sys.exit(f"no source file matches {query!r}")
    if len(matches) > 1:
        sys.exit(f"{query!r} matches several files:\n  " + "\n  ".join(matches))
    return matches[0]


def show(project, path):
    conflicts, reads = project.conflicts(path), project.raw_reads(path)
    print(f"{path}: {len(conflicts)} conflicts, {sum(map(len, reads.values()))} raw reads")
    for name, rank, ours, others in conflicts:
        print(f"\n{name}{RANKS[rank]}")
        print(f"    here   {ours.text}  ({ours.path}:{ours.line})")
        grouped = collections.defaultdict(list)
        for d in others:
            grouped[d.shape].append(d)
        for same in grouped.values():
            best = min(same, key=lambda d: (not d.defines, d.path not in project.finished))
            tags = [t for t, on in (("definition", best.defines), ("Matching", best.path in project.finished)) if on]
            more = f" and {len(same) - 1} more" if len(same) > 1 else ""
            print(f"    other  {best.text}  ({best.path}:{best.line}{more}){' ' + ', '.join(tags) if tags else ''}")
    if reads:
        print("\nraw reads")
    for offset, places in sorted(reads.items()):
        first = places[0]
        more = f"  (+{len(places) - 1})" if len(places) > 1 else ""
        print(f"    0x{offset:X}  line {first[0]}: {first[1][:90]}{more}")
        if offset >= MIN_FIELD_OFFSET:
            names = collections.OrderedDict(((t, n), p) for t, n, p in project.fields[offset])
            for (type_, name), where in list(names.items())[:MAX_FIELDS]:
                print(f"           field {type_} {name}  ({where})")


def summary(project):
    rows = []
    for path in project.unfinished & project.decls.keys():
        conflicts = project.conflicts(path)
        scalar = sum(c[1] == 0 for c in conflicts)
        rows.append((scalar, len(conflicts), sum(map(len, project.raw_reads(path).values())), path))
    print(f"{'sign/width':>10} {'conflicts':>10} {'raw reads':>10}  unfinished file")
    for scalar, total, reads, path in sorted(rows, key=lambda r: (-r[0], -r[2], r[3])):
        if total or reads:
            print(f"{scalar:>10} {total:>10} {reads:>10}  {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("unit", nargs="?")
    args = parser.parse_args()
    project = Project()
    if args.unit:
        show(project, find_unit(project, args.unit))
    else:
        summary(project)


if __name__ == "__main__":
    main()
