###
# Finds the multiply-adds that MWCC fuses, so that a Clang build rounds the same.
#
# MWCC turns a * b + c into one instruction that rounds once. Clang's own contraction picks other expressions. The rules
# here come from compiling small examples with the game's compiler and flags:
#   - The product must stand in the same expression as the sum. A variable, a cast or an inline function's result ends it.
#   - A product that is used again elsewhere is computed once, on its own.
#   - A product is not fused when its two factors share a subexpression that no earlier code has computed, such as
#     p->x * p->x or p->q->x * p->q->y. Variables do not count.
#   - Of two products in a sum, the left one is fused, unless it needs more registers. In a difference, the left one is.
#
# build_headless.py compiles in three steps. Clang writes unoptimised LLVM text, mark() hides the arithmetic and the
# loads in calls that the optimiser cannot look into, the optimiser inlines and merges, and fuse() decides and removes the calls.
###

import re

SCALARS = ("float", "double", "ptr", "i32", "i16", "i8", "i64")
DEFINITION = re.compile(r"^  (%[\w.$-]+) = (.*)$")
NAME = re.compile(r"%[\w.$-]+")
CALL_WEIGHT = 100


def functions(text):
    """Split LLVM text into the function bodies and what lies between them."""
    parts = re.split(r"^(define [^\n]*\{\n.*?^\}\n)", text, flags=re.M | re.S)
    return parts


def mark_function(body, defined, inline):
    lines = body.split("\n")
    arguments = set(NAME.findall(lines[0]))
    variables, pointers = {}, {}
    stores = {}
    escaped = set()  # their address goes to a function that is not inline, so MWCC keeps them in memory
    for line in lines[1:]:
        match = DEFINITION.match(line)
        name, code = match.groups() if match else (None, line.strip())
        if code.startswith("alloca "):
            variables[name] = code.split(",")[0].removeprefix("alloca ")
            pointers[name] = name
            continue
        names = [n for n in NAME.findall(code) if n in pointers]
        if not names:
            continue
        if code.startswith("getelementptr "):
            base = pointers[names[0]]
            if len(NAME.findall(re.sub(r"%(struct|union)[\w.]+", "", code))) > 1:
                escaped.add(base)
            pointers[name] = base
        elif code.startswith(("load ", "call void @llvm.memcpy", "call void @llvm.memset", "call void @llvm.lifetime")):
            pass
        elif code.startswith("store "):
            value, target = re.match(r"store (?:volatile )?(?:\[.*?\]|\S+) (.*), ptr (\S+?)(?:,|$)", code).groups()
            if value in pointers:
                escaped.add(pointers[value])
            if target in pointers:
                stores.setdefault(pointers[target], []).append(value)
        else:
            callee = re.search(r"call [^@]*@([\w.$]+)\(", code)
            if not (callee and callee[1] in inline):
                escaped.update(pointers[n] for n in names)
    # An inline function's parameter stands for the expression that was passed, unless the function changes it.
    parameters = {name for name, values in stores.items() if len(values) == 1 and values[0] in arguments}

    out = []
    for line in lines:
        match = DEFINITION.match(line)
        if not match:
            out.append(line)
            continue
        name, code = match.groups()
        sum_ = re.match(r"(fadd|fsub|fmul) (float|double) (\S+), ([^\s,]+)", code)
        load = re.match(r"load (\w+), ptr ([%@][\w.$-]+|\S+)", code)
        call = re.match(r"(?:tail )?call [^@\n]*?\b(float|double) @([\w.$]+)\(", code)
        if sum_:
            op, kind, a, b = sum_.groups()
            out.append(f"  {name} = call {kind} @mark.{op}.{kind}({kind} {a}, {kind} {b}) #900")
        elif load and load[1] in SCALARS and load[2] in pointers and pointers[load[2]] not in parameters | escaped:
            what = "variable"
            out += [f"  %m.{name[1:]} = {code}", f"  {name} = call {load[1]} @mark.{what}.{load[1]}({load[1]} %m.{name[1:]}) #900"]
        elif load and load[1] in ("float", "double") and pointers.get(load[2]) not in parameters:
            # The optimiser replaces a load by the value that was stored there. MWCC does so too late to matter here.
            out += [f"  %m.{name[1:]} = {code}", f"  {name} = call {load[1]} @mark.memory.{load[1]}({load[1]} %m.{name[1:]}) #900"]
        elif call and call[2] in defined:
            out += [f"  %m.{name[1:]} = {code}", f"  {name} = call {call[1]} @mark.variable.{call[1]}({call[1]} %m.{name[1:]}) #900"]
        else:
            out.append(line)
    return "\n".join(out)


def mark(text):
    """Hide sums, products and loads in calls. Takes Clang's output before any optimisation, without contraction."""
    defined = set(re.findall(r"^define [^@\n]*@([\w.$]+)\(", text, re.M))
    hints = set(re.findall(r"^attributes (#\d+) = \{[^\n]*\binlinehint\b", text, re.M))
    inline = {name for name, group in re.findall(r"^define [^@\n]*@([\w.$]+)\([^\n]*?\)[^#\n]* (#\d+) ", text, re.M) if group in hints}
    parts = functions(text)
    parts[1::2] = [mark_function(part, defined, inline) for part in parts[1::2]]
    tail = "".join(f"declare {k} @mark.{op}.{k}({k}, {k}) #900\n" for op in ("fadd", "fsub", "fmul") for k in ("float", "double"))
    tail += "".join(f"declare {k} @mark.{what}.{k}({k}) #900\n" for what in ("variable", "memory") for k in SCALARS)
    return "".join(parts) + "\n" + tail + "attributes #900 = { nounwind willreturn nocallback nofree nosync speculatable memory(none) }\n"


class Function:
    """The values of one optimised function, enough to follow an expression."""

    def __init__(self, body):
        self.lines = body.split("\n")
        self.code, self.position, self.uses, self.operands, self.indexes = {}, {}, {}, {}, {}
        for i, line in enumerate(self.lines[1:], 1):
            match = DEFINITION.match(line)
            name, code = match.groups() if match else (f"line {i}", line.strip())
            code = re.sub(r", ![\w.]+ !\d+", "", code)
            self.code[name], self.position[name] = code, i
            self.operands[name] = [] if line and line[0] != " " else NAME.findall(re.sub(r"label %[\w.$-]+", "", code))
            for used in self.operands[name]:
                self.uses.setdefault(used, []).append(name)
            index = self.index(name)
            if index:
                self.uses.setdefault(index, []).append(name)
        self.stores = []
        for name, code in self.code.items():
            match = re.match(r"store .*, ptr ([%@][\w.$-]+|\S+)", code) or re.search(r"@llvm\.mem\w+[\w.]*\(ptr (?:[a-z_]+(?:\(.*?\))? (?:\d+ )?)*([%@][\w.$-]+)", code)
            if match:
                self.stores.append((self.position[name], self.object(match[1])))

    def kind(self, name):
        code = self.code.get(name)
        if code is None:
            return "leaf"
        call = re.match(r"(?:tail |notail |musttail )?call .*?@([\w.$]+)\(", code)
        if call:
            if call[1].startswith("mark."):
                return call[1].split(".")[1]
            return "call" if not call[1].startswith("llvm.") else "intrinsic"
        return code.split(" ")[0]

    def index(self, name):
        """The key of a variable array offset. MWCC steps a pointer through a loop, so a loop's counter has none."""
        code = self.code.get(name, "")
        if not code.startswith("getelementptr "):
            return None
        names = self.operands[name]
        variable = [n for n in names[1:] if not re.match(r"%(struct|union)\.", n)]
        if not variable:
            return None
        base = variable[-1]
        while True:
            step = re.match(r"add (?:nuw |nsw )*i\d+ (%[\w.$-]+), -?\d+$", self.code.get(base, ""))
            if not step:
                break
            base = step[1]
        source = base
        while self.kind(source) in ("variable", "sext", "zext", "trunc") and self.operands[source]:
            source = self.operands[source][0]
        if self.kind(source) == "phi":
            return None
        size = code.split(",")[0].split(" ")[-1] if "[" not in code else re.sub(r"^.*?\[\d+ x (.*?)\],.*$", r"\1", code)
        return f"index {base} {size}"

    def parts(self, name):
        """The operands that belong to the same expression."""
        kind = self.kind(name)
        if kind in ("leaf", "variable", "phi", "select", "call", "alloca"):
            return []
        found = [n for n in self.operands[name] if n in self.code]
        return [n for n in found if self.kind(n) == "load"] if kind == "memory" else found

    def cheap(self, name):
        """A variable and a constant. MWCC computes such a pair each time."""
        if self.kind(name) not in ("fadd", "fsub", "fmul", "fdiv"):
            return False
        values = self.values(name)
        return any(not v.startswith("%") for v in values) and all(self.kind(v) in ("leaf", "variable", "phi") for v in values)

    def values(self, name):
        """The two operands of an operation."""
        code = self.code[name]
        code = code[code.index("(") + 1:code.rindex(")")] if code.startswith(("call", "tail")) else code
        return [v.split(" ")[-1] for v in code.split(", ")[:2]]

    def closure(self, name):
        found, todo = set(), [name]
        while todo:
            name = todo.pop()
            if name not in found:
                found.add(name)
                todo += self.parts(name)
        return found

    def root(self, name):
        while True:
            users = self.uses.get(name, [])
            if len(users) != 1 or self.kind(users[0]) not in ("fadd", "fsub", "fmul", "fdiv", "fneg", "fpext", "fptrunc", "fcmp", "intrinsic"):
                return name
            name = users[0]

    def object(self, pointer):
        """The variable that an address lies in, or None for an address that comes from a pointer."""
        while pointer.startswith("%") and self.kind(pointer) == "getelementptr":
            pointer = re.search(r"\bptr ([%@][\w.$-]+)", self.code[pointer])[1] if self.operands[pointer] else pointer
            if pointer.startswith("@"):
                break
        return pointer if pointer.startswith("@") or self.kind(pointer) == "alloca" else None

    def changed(self, node, one, other):
        """Whether MWCC reads the memory behind a value again, because of a store between two of its uses."""
        first, last = sorted((self.position[one], self.position[other]))
        between = [target for position, target in self.stores if first <= position < last]
        if not between or node not in self.code:
            return False
        for name in self.closure(node):
            if self.kind(name) in ("load", "memory"):
                source = re.search(r"^load .*?, ptr ([^\s,]+)", self.code[name])
                if not source and self.operands[name] and self.kind(self.operands[name][0]) == "load":
                    continue
                source = source and self.object(source[1])
                if any(source is None or target is None or source == target for target in between):
                    return True
        return False

    def shared(self, product, statement):
        """Whether the factors of a product share something that is computed for this product alone."""
        inside = self.closure(product)

        def known(node):
            """Computed before, or for another part of the statement too."""
            return any(user not in inside and (user in statement or self.position[user] < self.position[product]
                                               and not self.changed(node, user, product)) for user in self.uses.get(node, []))

        def nodes(name):
            found, todo = set(), [name]
            while todo:
                name = todo.pop()
                kind = self.kind(name)
                if name not in self.code or name in found or kind in ("variable", "phi", "select", "call", "alloca"):
                    continue
                index = self.index(name)
                if index and not known(index):
                    found.add(index)
                if kind in ("getelementptr", "sitofp", "uitofp", "fpext", "fptrunc", "sext", "zext", "trunc", "add"):
                    todo += self.operands[name]
                elif not known(name):
                    if not self.cheap(name):
                        found.add(name)
                    todo += self.parts(name)
            return found

        a, b = map(nodes, self.values(product))
        return bool(a & b)

    def weight(self, name):
        """How many registers an expression needs, as in Sethi and Ullman's numbering."""
        if not name.startswith("%"):
            return 0
        kind = self.kind(name)
        if kind == "variable" and self.operands[name]:
            return CALL_WEIGHT if self.kind(self.operands[name][0]) == "call" else 1
        if kind == "variable":
            return 0
        if kind == "call":
            return CALL_WEIGHT
        if kind in ("fneg", "fpext", "fptrunc"):
            return self.weight(self.operands[name][0]) if self.operands[name] else 0
        if kind in ("fadd", "fsub", "fmul", "fdiv") and len(self.uses.get(name, [])) == 1:
            a, b = map(self.weight, self.values(name))
            return a + 1 if a == b else max(a, b)
        return 1

    def choose(self, name, op, a, b):
        """The product that is fused into a sum, if any, the operand that it comes from, and whether that negates it."""
        def single(x):
            return not any(user != name and not self.changed(x, user, name) for user in self.uses[x]) and self.uses[x].count(name) == 1

        statement = self.closure(self.root(name))
        fit = [x for x in (a, b) if self.kind(x) == "fmul" and single(x) and not self.shared(x, statement)]
        if fit:
            x = b if len(fit) == 2 and op == "fadd" and self.weight(a) > self.weight(b) else fit[0]
            return x, x, False
        for x in (a, b) if op == "fadd" else (b,):
            product = self.operands[x][0] if self.kind(x) == "fneg" and single(x) and self.operands[x] else None
            if product and self.kind(product) == "fmul" and len(self.uses[product]) == 1 and not self.shared(product, statement):
                return product, x, True
        return None, None, False


def fuse_function(body):
    function = Function(body)
    lines = function.lines
    count = 0
    for i, line in enumerate(lines):
        match = re.match(r"  (%[\w.$-]+) = (?:tail |notail )?call [^@]*@mark\.(\w+)\.(\w+)\((.*)\)", line)
        if not match:
            continue
        result, what, kind, values = match.groups()
        if what in ("variable", "memory"):
            value = re.sub(r"^\w+ (?:(?!getelementptr|inttoptr)[a-z_]+(?:\([^()]*\))? )*", "", values)
            lines[i] = f"  {result} = freeze {kind} {value}"
            continue
        a, b = (v.split(" ")[-1] for v in values.split(", "))
        product, operand, negated = function.choose(result, what, a, b) if what != "fmul" else (None, None, False)
        if not product:
            lines[i] = f"  {result} = {what} {kind} {a}, {b}"
            continue
        count += 1
        t = f"%fuse{count}"
        x, y = function.values(product)
        # c - x * y is fnmsub, -(x * y - c), which differs from c + -x * y in the sign of a zero.
        c = b if operand == a else a
        negate = (operand == b and what == "fsub") != negated
        minus = negate or what == "fsub" and not negated
        new = []
        out = f"{t}.n" if negate else result
        if minus:
            new.append(f"{t}.c = fneg {kind} {c}")
            c = f"{t}.c"
        helper = "platformMultiplyAdd" if kind == "float" else "platformFusedMultiplyAdd"
        new.append(f"{out} = call {kind} @{helper}({kind} {x}, {kind} {y}, {kind} {c})")
        if negate:
            new.append(f"{result} = fneg {kind} {out}")
        lines[i] = "\n".join("  " + n for n in new)
    return "\n".join(lines)


def fuse(text):
    """Decide which marked sums are fused and remove the marks. Takes the optimiser's output."""
    parts = functions(text)
    parts[1::2] = map(fuse_function, parts[1::2])
    text = re.sub(r"^(?:; Function Attrs:[^\n]*\n)?declare [^\n]*@mark\.[^\n]*\n", "", "".join(parts), flags=re.M)
    if "@mark." in text:
        raise ValueError("a mark was left over")
    for kind, helper in (("float", "platformMultiplyAdd"), ("double", "platformFusedMultiplyAdd")):
        if f"@{helper}(" in text:
            text += f"\ndeclare {kind} @{helper}({kind}, {kind}, {kind})\n"
    return text
