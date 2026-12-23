import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const [cases, archivePath, modules] = JSON.parse(readFileSync(0, "utf8"));
let signals = 0;
const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
    env: {
        OSResumeThread(thread) { assert.equal(thread, state); },
        OSDisableInterrupts() { return 1; },
        OSSignalSemaphore(address) {
            assert.equal(address, state + 0x320);
            signals++;
        },
        OSRestoreInterrupts(enabled) { assert.equal(enabled, 1); },
    },
});
const wasm = instance.exports;
const state = wasm.gDataDecompressorValues.value;
const header = wasm.__heap_base.value;
const src = header + 32;
const archive = readFileSync(archivePath);
const dst = src + archive.length + 32;
wasm.memory.grow(64);
const memory = Buffer.from(wasm.memory.buffer);
const guard = Buffer.alloc(32, 0xa5);

function decode(widths, data, size, expected, label) {
    memory.writeUInt32LE(widths, header);
    // A file descriptor's flags are in its top bits, as on the console.
    memory.writeUInt32LE(0x40000000 | size, header + 4);
    memory.writeUInt32LE(data.length, header + 12);
    memory.set(data, src);
    memory.fill(0xa5, dst - 32, dst + size + 32);
    signals = 0;
    wasm.SetReadParameters(header, src, dst, 0);
    wasm.DecompressDiskData();
    assert.equal(memory.readUInt32LE(state + 0x358), dst + expected.length, label);
    assert.ok(memory.subarray(dst, dst + expected.length).equals(expected), label);
    assert.deepEqual(memory.subarray(dst - 32, dst), guard);
    assert.deepEqual(memory.subarray(dst + expected.length, dst + size + 32),
                     Buffer.alloc(size - expected.length + 32, 0xa5));
    assert.ok(memory.subarray(src, src + data.length).equals(data), label);
    assert.equal(memory.readInt8(state + 0x360), -1 - signals, label);
    assert.equal(memory[state + 0x365], 1, label);
}

for (const [index, test] of cases.entries()) {
    const [widths, size, data, output, left, offset, bits, available, error] = test;
    const label = "Stream " + index;
    decode(widths, Buffer.from(data, "hex"), size, Buffer.from(output, "hex"), label);
    assert.equal(memory.readInt32LE(state + 0x338), left, label);
    assert.equal(memory.readUInt32LE(state + 0x340), offset, label);
    assert.equal(memory.readUInt32LE(state + 0x344), bits, label);
    assert.equal(memory[state + 0x361], available, label);
    assert.equal(memory[state + 0x364], error, label);
    assert.equal(signals, 0);
}

let bytes = 0;
for (const [widths, offset, length, path] of modules) {
    const data = archive.subarray(offset, offset + length);
    const expected = readFileSync(path);
    assert.equal(data.length, length);
    decode(widths, data, expected.length, expected, path);
    assert.equal(memory.readInt32LE(state + 0x338), 0, path);
    assert.equal(memory[state + 0x364], 0, path);
    assert.equal(signals, Math.floor(length / 0x8000), path);
    bytes += expected.length;
}
assert.equal(cases.length, 1024);
assert.equal(modules.length, 3);
console.log(cases.length + " disc streams matched PowerPC and " + bytes + " bytes matched all three RELs");
