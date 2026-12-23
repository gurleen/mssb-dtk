"""Compare the matrix library and the C library's maths of the headless build with the original code, bit for bit.

Build first with: python3 tools/build_headless.py
Unicorn has no paired singles, so paired_singles.py carries out those instructions. The estimate tables there and in
platform/headless/estimate.c have the same origin: the test checks their precision, not each value.
"""

import json
from pathlib import Path
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "wasm"))
from harness import RETURN_PC, ROOT, GameCube, wasm_ld
from paired_singles import PairedSingles, fres, frsqrte, trap_estimates
from unicorn.ppc_const import UC_PPC_REG_3, UC_PPC_REG_FPR1, UC_PPC_REG_LR

OBJECTS = ROOT / "build/headless/obj"
A, B, OUT = 0x81600000, 0x81601000, 0x81602000

# name: argument kinds (a, b input buffers; o output buffer; f float; axis; n count), size of the output, returns
CASES = {
    "PSVECAdd": ("abo", 12, ""), "PSVECSubtract": ("abo", 12, ""), "PSVECScale": ("afo", 12, ""),
    "PSVECNormalize": ("ao", 12, ""), "PSVECMag": ("a", 0, "f"), "PSVECDotProduct": ("ab", 0, "f"),
    "PSVECCrossProduct": ("abo", 12, ""), "PSVECSquareDistance": ("ab", 0, "f"), "PSVECDistance": ("ab", 0, "f"),
    "PSMTXIdentity": ("o", 48, ""), "PSMTXCopy": ("ao", 48, ""), "PSMTXConcat": ("abo", 48, ""), "PSMTXTranspose": ("ao", 48, ""),
    "PSMTXInverse": ("ao", 48, "i"), "PSMTXTrans": ("offf", 48, ""), "PSMTXTransApply": ("aofff", 48, ""), "PSMTXScale": ("offf", 48, ""),
    "PSMTXScaleApply": ("aofff", 48, ""), "PSMTXRotRad": ("oxf", 48, ""), "PSMTXRotAxisRad": ("oaf", 48, ""), "PSMTXQuat": ("oa", 48, ""),
    "PSMTXReorder": ("ao", 48, ""), "PSMTXMultVec": ("abo", 12, ""), "PSMTXMultVecArray": ("abon", 48, ""), "PSMTXMultVecSR": ("abo", 12, ""),
    "PSMTX44Identity": ("o", 64, ""), "PSMTX44Copy": ("ao", 64, ""), "PSMTX44Concat": ("abo", 64, ""), "PSMTX44RotRad": ("oxf", 64, ""),
    "PSMTX44MultVec": ("abo", 12, ""), "PSMTX44MultVecArray": ("abon", 48, ""),
    "PSQUATAdd": ("abo", 16, ""), "PSQUATScale": ("afo", 16, ""), "PSQUATMultiply": ("abo", 16, ""), "PSQUATDotProduct": ("ab", 0, "f"),
    "PSQUATNormalize": ("ao", 16, ""), "C_QUATRotAxisRad": ("oaf", 16, ""), "C_QUATMtx": ("oa", 16, ""), "C_QUATSlerp": ("abof", 16, ""),
    "C_MTXLookAt": ("oabc", 48, ""), "C_MTXLightOrtho": ("offffffff", 48, ""), "C_MTXFrustum": ("offffff", 64, ""),
    "C_MTXOrtho": ("offffff", 64, ""), "C_MTX44Inverse": ("ao", 64, "i"),
    "sinf": ("f", 0, "f"), "cosf": ("f", 0, "f"),
    "sin": ("d", 0, "d"), "cos": ("d", 0, "d"), "tan": ("d", 0, "d"), "acos": ("u", 0, "d"), "asin": ("u", 0, "d"),
    "atan2": ("dd", 0, "d"), "pow": ("pd", 0, "d"),
}
ROUNDS = 200
TEXT = 0x80008E00, 0xDD540  # .text of main.dol

SCRIPT = """
import { readFileSync } from "node:fs";
const [path] = process.argv.slice(2);
const { exports } = new WebAssembly.Instance(new WebAssembly.Module(readFileSync(path)),
  { host: new Proxy({}, { get: () => () => { throw new Error("host call"); } }) });
const base = exports.__heap_base.value, memory = exports.memory;
memory.grow(1);
const view = () => new DataView(memory.buffer);
const places = { a: base + 0x1000, b: base + 0x2000, c: base + 0x2100, o: base + 0x3000 };
const out = [];
for (const [name, kinds, size, returns, a, b, values] of JSON.parse(readFileSync(0, "utf8"))) {
  a.forEach((x, i) => view().setUint32(places.a + 4 * i, x, true));
  b.forEach((x, i) => view().setUint32(places.b + 4 * i, x, true));
  for (let i = 0; i < 64; i += 4) view().setUint32(places.o + i, 0, true);
  let next = 0;
  const args = [...kinds].map((kind) => places[kind] ?? values[next++]);
  const result = exports[name](...args), bits = [];
  for (let i = 0; i < size; i += 4) bits.push(view().getUint32(places.o + i, true));
  if (returns) {
    const v = new DataView(new ArrayBuffer(8));
    v.setFloat64(0, result);
    bits.push(returns === "i" ? result : v.getBigUint64(0).toString(16));
  }
  out.push(bits);
}
console.log(JSON.stringify(out));
"""


def bits(value):
    return struct.unpack(">I", struct.pack(">f", value))[0]


def single(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def same(a, b):
    """Equal bits, or both NaN: the console and WebAssembly give NaN different signs."""
    def nan(x):
        return int(x, 16) & (2**63 - 1) > 0x7FF << 52 if isinstance(x, str) else x & 0x7FFFFFFF > 0x7F800000
    return a == b or isinstance(a, str) == isinstance(b, str) and nan(a) and nan(b)


def check_estimates(rng):
    for _ in range(20000):
        x = rng.uniform(1, 4) * 2.0 ** rng.randrange(-60, 60)
        assert abs(frsqrte(x) * x ** 0.5 - 1) < 1 / 4096, x
        assert abs(fres(single(x)) * single(x) - 1) < 1 / 4096, x


def main():
    game, rng = GameCube(), random.Random(1)
    cpu, jobs, expected = game.cpu, [], []
    paired = PairedSingles(cpu)
    trap_estimates(cpu, *TEXT)
    check_estimates(rng)
    for name, (kinds, size, returns) in CASES.items():
        for turn in range(ROUNDS):
            scale = rng.choice((0.01, 1, 1, 100))
            a, b = ([bits(rng.choice((0.0, 1.0, -1.0)) if rng.random() < 0.15 else rng.uniform(-scale, scale)) for _ in range(n)] for n in (16, 128))
            values = [{"f": lambda: single(rng.uniform(-scale, scale)), "d": lambda: rng.uniform(-scale, scale) * 6, "u": lambda: rng.uniform(-1, 1),
                       "p": lambda: rng.uniform(0, scale), "x": lambda: ord(rng.choice("xyzXYZ")), "n": lambda: 4}[k]() for k in kinds if k not in "abco"]
            jobs.append((name, kinds, size, returns, a, b, values))
            cpu.mem_write(A, struct.pack(">16I", *a))
            cpu.mem_write(B, struct.pack(">128I", *b))
            cpu.mem_write(OUT, bytes(64))
            integers, floats, rest = [], [], iter(values)
            for kind in kinds:
                if kind in "abco":
                    integers.append({"a": A, "b": B, "c": B + 0x100, "o": OUT}[kind])
                else:
                    (integers if kind in "xn" else floats).append(next(rest))
            for i, value in enumerate(floats):
                cpu.reg_write(UC_PPC_REG_FPR1 + i, struct.unpack(">Q", struct.pack(">d", value))[0])
            for i, value in enumerate(integers):
                cpu.reg_write(UC_PPC_REG_3 + i, value)
            cpu.reg_write(UC_PPC_REG_LR, RETURN_PC)
            paired.forget()
            paired.start(game.address[name], RETURN_PC)
            row = list(struct.unpack(f">{size // 4}I", cpu.mem_read(OUT, size)))
            if returns == "i":
                row.append(cpu.reg_read(UC_PPC_REG_3))
            elif returns:
                row.append(f"{cpu.reg_read(UC_PPC_REG_FPR1):x}")
            expected.append(row)

    module, script = OBJECTS.parent / "maths.wasm", OBJECTS.parent / "maths.mjs"
    subprocess.run([*wasm_ld(), "--no-entry", "--gc-sections", "--export-memory", "--export=__heap_base",
                    *("--export=" + name for name in CASES), "-o", module, *sorted(OBJECTS.glob("*.o"))], check=True)
    script.write_text(SCRIPT)
    output = json.loads(subprocess.run(["node", script, module], input=json.dumps(jobs), capture_output=True, text=True, check=True).stdout)

    failed = False
    for name in CASES:
        wrong = [i for i, job in enumerate(jobs) if job[0] == name and not all(map(same, output[i], expected[i]))]
        if wrong:
            failed = True
            i = wrong[0]
            print(f"{name}: {len(wrong)}/{ROUNDS} differ\n  arguments {jobs[i][4:]}\n  got      {output[i]}\n  expected {expected[i]}")
    print("FAILED" if failed else f"PASSED: {len(CASES)} functions, {ROUNDS} random calls each")
    return failed


if __name__ == "__main__":
    sys.exit(main())
