// For test_asset_swap.py: unpacks files of the disc, swaps them with the compiled asset_swap.c and writes both versions.
//   node asset_swap.mjs module.wasm ZZZZ.dat folder < list of [offset, compressed size, size and flag, bits, bits]
import { closeSync, openSync, readFileSync, readSync, writeFileSync } from "node:fs";
import { join } from "node:path";

const [modulePath, archivePath, folder] = process.argv.slice(2);
const files = JSON.parse(readFileSync(0, "utf8"));
const archive = openSync(archivePath, "r");
let memory;
const string = (at) => {
  const bytes = new Uint8Array(memory.buffer, at);
  return Buffer.from(bytes.subarray(0, bytes.indexOf(0))).toString("latin1");
};
const env = {
  OSPanic(file, line, format, values) {
    let next = values;
    const view = new DataView(memory.buffer);
    throw new Error(string(format).trim().replace(/%[xs]/g, (code) => {
      const value = view.getUint32((next += 4) - 4, true);
      return code === "%s" ? string(value) : value.toString(16);
    }));
  },
  memset: (at, value, size) => (new Uint8Array(memory.buffer, at, size).fill(value), at),
  memcpy: (to, from, size) => (new Uint8Array(memory.buffer).copyWithin(to, from, from + size), to),
};
const { exports } = new WebAssembly.Instance(new WebAssembly.Module(readFileSync(modulePath)), { env });
memory = exports.memory;

function unpack(packed, size, distanceBits, countBits) {
  const out = new Uint8Array(size);
  let word = 0, left = 0, next = 0, at = 0;
  const bits = (count) => {
    let value = 0;
    while (count > 0) {
      if (left === 0) {
        word = packed.readUInt32BE(next);
        next += 4;
        left = 32;
      }
      const take = Math.min(count, left);
      value = value * 2 ** take + (word >>> 0) % 2 ** take;
      word = Math.floor(word / 2 ** take);
      left -= take;
      count -= take;
    }
    return value;
  };
  while (at < size) {
    if (bits(1)) {
      out[at++] = bits(8);
    } else {
      const distance = bits(distanceBits) + 1;
      for (let count = bits(countBits) + 2; count > 0; count--, at++) out[at] = out[at - distance];
    }
  }
  return out;
}

const GUARD = 64;
const start = Math.ceil(exports.__heap_base.value / 32) * 32 + GUARD;
const disk = start - GUARD; // the name of the archive, which also guards the front
const results = [];
for (const [index, offset, packedSize, sizeAndFlag, distanceBits, countBits] of files) {
  const packed = Buffer.alloc(Math.ceil(packedSize / 32) * 32);
  readSync(archive, packed, 0, packed.length, offset);
  const before = sizeAndFlag >>> 28 ? unpack(packed, sizeAndFlag & 0xfffffff, distanceBits, countBits) : packed;
  const needed = start + before.length + GUARD - memory.buffer.byteLength;
  if (needed > 0) memory.grow(Math.ceil(needed / 65536));
  const bytes = new Uint8Array(memory.buffer);
  bytes.fill(0xa5, disk, start + before.length + GUARD);
  bytes.set(Buffer.from("ZZZZ.dat\0"), disk);
  bytes.set(before, start);
  const front = Buffer.from(bytes.subarray(disk, start));
  let error = null;
  try {
    exports.assetToHost(start, before.length, offset, disk);
    if (!front.equals(bytes.subarray(disk, start)) || bytes.subarray(start + before.length, start + before.length + GUARD).some((x) => x !== 0xa5)) {
      error = "wrote outside the file";
    }
  } catch (caught) {
    error = String(caught);
  }
  writeFileSync(join(folder, `${index}.before`), before);
  writeFileSync(join(folder, `${index}.after`), bytes.subarray(start, start + before.length));
  results.push([index, error]);
}
// A place in the archive where no file starts has to be reported.
let unknown = null;
try {
  exports.assetToHost(start, 32, 1, disk);
} catch (caught) {
  unknown = String(caught);
}
closeSync(archive);
console.log(JSON.stringify({ results, unknown }));
