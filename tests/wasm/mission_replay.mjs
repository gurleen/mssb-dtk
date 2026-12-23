// Run the decompiled code in V8 against results from the original PowerPC code.
import assert from "node:assert/strict";
import { createReadStream, readFileSync } from "node:fs";
import { createInterface } from "node:readline";

const [, , binary, cases] = process.argv;
const module = new WebAssembly.Module(readFileSync(binary));
const first = new WebAssembly.Instance(module).exports;
const second = new WebAssembly.Instance(module).exports;
const lines = createInterface({ input: createReadStream(cases), crlfDelay: Infinity });
const records = lines[Symbol.asyncIterator]();
const spec = JSON.parse((await records.next()).value);
const stateSize = 0x4508;

function memory(instance) {
    return Buffer.from(instance.memory.buffer);
}

function state(instance) {
    const start = instance.g_Challenge.value;
    return memory(instance).subarray(start, start + stateSize);
}

// The only nonzero multibyte fields in the synthetic save are scout table pointers.
// Translate them by offset within the table, preserving all other bytes.
function translate(encoded, instance) {
    const bytes = Buffer.from(encoded, "base64");
    assert.equal(bytes.length, stateSize);
    for (let i = 0; i < 54; i++) {
        const slot = i * 0x34;
        const offset = bytes.readUInt32BE(slot) - spec.scouts;
        assert.equal(offset, 28 * i);
        bytes.writeUInt32LE(instance.scoutFlagTables.value + offset, slot);
    }
    return bytes;
}

function advance(instance, expected) {
    for (const name of spec.updates) instance[name]();
    const result = state(instance);
    const diff = result.findIndex((byte, i) => byte !== expected[i]);
    if (diff >= 0) {
        assert.fail(`Mission state +0x${diff.toString(16)} expected ${expected[diff]}, got ${result[diff]}`);
    }
}

function check(test) {
    const mem = memory(first);
    const settings = first.g_d_GameSettings.value;
    mem[settings + 7] = test.mode;
    mem[settings + 0x37] = test.level;
    mem.writeInt32LE(test.captain, first.Static_Stats_Tables.value + 0x46e4);
    translate(test.input, first).copy(state(first));
    const snapshot = Buffer.from(mem);
    const expected = translate(test.expected, first);

    advance(first, expected);
    for (const [k, name] of spec.counts.entries()) {
        assert.equal(first[name](), test.counts[k], name);
    }
    for (let i = 0; i < 54; i++) {
        for (const [k, name] of spec.functions.entries()) {
            assert.equal(first[name](i), test.values[i][k], `${name}(${i})`);
        }
        for (let j = 0; j < 10; j++) {
            assert.equal(first.isStarMissionComplete(i, j), test.stars[i][j],
                         `isStarMissionComplete(${i}, ${j})`);
        }
    }
    assert.ok(state(first).equals(expected), "A query changed the mission state");

    // Both instances use the same module and therefore the same pointer layout.
    for (const instance of [first, second]) {
        snapshot.copy(memory(instance));
        advance(instance, expected);
    }
}

let count = 0;
for await (const line of records) {
    const test = JSON.parse(line);
    try {
        check(test);
    } catch (cause) {
        throw new Error(`Difficulty ${test.level}, team ${test.team}, seed ${test.seed}`, { cause });
    }
    count++;
}
assert.equal(count, 4 * 6 * 16);
console.log(`${count} rosters matched PowerPC, including ${count * 54 * 10} mission checks and two restores per roster`);
