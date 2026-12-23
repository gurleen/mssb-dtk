#!/usr/bin/env node
// Runs build/headless/game.wasm (tools/build_headless.py) with the files of the disc, without graphics or sound.
//
//   node tests/headless/run.mjs [--retraces N] [--frames N] [--dump file.jsonl] [--memory N:file] [--quiet]
//
// --retraces  stop after N video frames (default 3600, or no limit with --frames)
// --frames    stop after N simulated frames, counted over all matches
// --dump      write the fields of tests/headless/state_fields.json after each simulated frame, one JSON line each
// --memory    write the whole memory after simulated frame N
// --quiet     leave out the game's own reports
//
// It prints how far the game got and a hash of the memory. Two runs with the same arguments give the same hash.

import { createHash } from "node:crypto";
import { closeSync, existsSync, openSync, readFileSync, readSync, writeFileSync, writeSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { parseArgs } from "node:util";

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, "../..");
const { values: options } = parseArgs({
  options: {
    retraces: { type: "string" },
    frames: { type: "string", default: "Infinity" },
    dump: { type: "string" },
    memory: { type: "string" },
    fields: { type: "string", default: join(here, "state_fields.json") },
    build: { type: "string", default: join(root, "build/headless") },
    quiet: { type: "boolean", default: false },
  },
});

const lastRetrace = Number(options.retraces ?? (options.frames === "Infinity" ? 3600 : Infinity));
const discFiles = { 1: "aaaa.dat", 2: "ZZZZ.dat" }; // the numbers are those of platform/include/platform.h
const descriptors = {};
let memory, retraces = 0, frames = 0, output = "";

class Finished extends Error {}

const text = (address, length) => new TextDecoder("latin1").decode(new Uint8Array(memory.buffer, address, length));

const TYPES = { u8: [1, "getUint8"], s8: [1, "getInt8"], u16: [2, "getUint16"], s16: [2, "getInt16"],
  u32: [4, "getUint32"], s32: [4, "getInt32"], f32: [4, "getUint32"] }; // f32: the bits

// Finds each field's address. A name that several files use for a static needs "unit", the name of the file.
function resolveFields(fields, symbols) {
  return fields.map((field) => {
    const found = (symbols[field.module]?.[field.symbol] ?? []).filter(([, , unit]) => !field.unit || unit.endsWith(`.${field.unit}`));
    if (found.length !== 1) throw new Error(`${field.module} has ${found.length} variables called ${field.symbol}`);
    const [size, read] = TYPES[field.type];
    const offset = Number(field.offset ?? 0), count = field.count ?? 1;
    if (offset + size * count > found[0][1]) throw new Error(`${field.name} is outside ${field.symbol}`);
    return { name: field.name, address: found[0][0] + offset, size, read, count, list: field.count !== undefined && count !== 1 };
  });
}

let fields = [], dump;
if (options.dump) {
  if (!existsSync(options.fields)) throw new Error(`${options.fields} does not exist`);
  fields = resolveFields(JSON.parse(readFileSync(options.fields, "utf8")), JSON.parse(readFileSync(join(options.build, "symbols.json"), "utf8")));
  dump = openSync(options.dump, "w");
}

function dumpState() {
  const view = new DataView(memory.buffer), values = {};
  for (const { name, address, size, read, count, list } of fields) {
    const all = Array.from({ length: count }, (_, i) => view[read](address + i * size, true));
    values[name] = list ? all : all[0];
  }
  output += JSON.stringify({ frame: frames, values }) + "\n";
  if (output.length > 1 << 20) {
    writeSync(dump, output);
    output = "";
  }
}

const host = {
  report(address, length) {
    if (!options.quiet || text(address, 9) === "[retrace ") process.stdout.write(text(address, length));
  },
  panic(address, length) {
    throw new Error(`The game stopped at retrace ${retraces}: ${text(address, length)}`);
  },
  readFile(entry, offset, destination, size) {
    const file = (descriptors[entry] ??= openSync(join(root, "orig/GYQE01/files", discFiles[entry]), "r"));
    const bytes = new Uint8Array(memory.buffer, destination, size);
    const read = readSync(file, bytes, 0, size, offset);
    bytes.fill(0, read); // the last file ends inside a block of 32 bytes
    return read > size - 32 ? size : read;
  },
  retrace(count) {
    retraces = count;
    if (count >= lastRetrace) throw new Finished();
  },
  simulated() {
    frames++;
    if (dump !== undefined) dumpState();
    if (options.memory?.startsWith(`${frames}:`)) {
      writeFileSync(options.memory.slice(options.memory.indexOf(":") + 1), new Uint8Array(memory.buffer));
    }
    if (frames >= Number(options.frames)) throw new Finished();
  },
};

const module = new WebAssembly.Module(readFileSync(join(options.build, "game.wasm")));
const { exports } = new WebAssembly.Instance(module, { host });
memory = exports.memory;
const start = performance.now();
let failure;
try {
  exports.gameMain();
  failure = new Error("main returned");
} catch (error) {
  if (!(error instanceof Finished)) failure = error;
}
if (dump !== undefined) {
  writeSync(dump, output);
  closeSync(dump);
}
const hash = createHash("sha256").update(new Uint8Array(memory.buffer)).digest("hex").slice(0, 16);
console.log(`${retraces} retraces, ${frames} simulated frames, ${((performance.now() - start) / 1000).toFixed(1)} s, memory ${hash}`);
if (failure) {
  console.error(failure.stack);
  process.exitCode = 1;
}
