// The state of all the game's variables in the C build. state.py explains the common form and does the same for the original.

import { closeSync, mkdirSync, openSync, readFileSync, writeFileSync, writeSync } from "node:fs";
import { dirname } from "node:path";

const MODULES = ["main", "menus", "game"];

export function sizeOf(type) {
  return type[0] === "p" ? 4 : type[0] === "a" ? type[1] * type[3] : type[1];
}

// Finds the members that steps such as [".pos", "[*]", ".x"] name: [first bit, bits, type, name, is a bit-field] of each.
export function select(type, steps, bit = 0, name = "") {
  if (!steps.length) return [[bit, 8 * sizeOf(type), type, name, false]];
  const [step, ...rest] = steps;
  if (step[0] === "[") {
    if (type[0] !== "a") return [];
    const [first, last] = step.slice(1, -1).split("-");
    const from = first === "*" ? 0 : Number(first), to = first === "*" ? type[1] - 1 : Math.min(Number(last ?? first), type[1] - 1);
    const found = [];
    for (let i = from; i <= to; i++) found.push(...select(type[2], rest, bit + 8 * i * type[3], `${name}[${i}]`));
    return found;
  }
  if (type[0] !== "s" && type[0] !== "u") return [];
  for (const [member, offset, inner, width] of type[3]) {
    const start = bit + (width !== undefined ? offset : 8 * offset);
    if (member === step.slice(1)) {
      if (width !== undefined) return rest.length ? [] : [[start, width, inner, name + step, true]];
      return select(inner, rest, start, name + step);
    }
    if (member === "" && width === undefined) {
      const found = select(inner, steps, start, name);
      if (found.length) return found;
    }
  }
  return [];
}

// All numbers in a type, in the form that select() gives. Of a union, every member.
export function leaves(type, bit = 0, name = "") {
  if (type[0] === "n" || type[0] === "p") return sizeOf(type) ? [[bit, 8 * sizeOf(type), type, name, false]] : [];
  if (type[0] === "a") {
    const found = [];
    for (let i = 0; i < type[1]; i++) found.push(...leaves(type[2], bit + 8 * i * type[3], `${name}[${i}]`));
    return found;
  }
  return type[3].flatMap(([member, offset, inner, width]) => width !== undefined
    ? [[bit + offset, width, inner, `${name}.${member}`, true]]
    : leaves(inner, bit + 8 * offset, member ? `${name}.${member}` : name));
}

export class Layout {
  constructor(path) {
    const stored = JSON.parse(readFileSync(path, "utf8"));
    this.variables = stored.variables;
    this.types = stored.types;
    this.signature = stored.signature;
    for (const type of this.types) {
      if (type[0] === "a") type[2] = this.types[type[2]];
      else if (type[0] === "s" || type[0] === "u") for (const member of type[3]) member[2] = this.types[member[2]];
    }
    this.structures = new Map(Object.entries(stored.structures).map(([name, type]) => [name, this.types[type]]));
    this.byKey = new Map(this.variables.map((variable) => [variable.key, variable]));
  }
}

// Writes the hashes and dumps. memory() gives the program's memory, which moves when it grows.
export class Tracker {
  constructor(layout, memory, { hashFile, dumps = [] }) {
    this.layout = layout;
    this.memory = memory;
    this.dumps = new Map(dumps.map((text) => [Number(text.slice(0, text.indexOf(":"))), text.slice(text.indexOf(":") + 1)]));
    this.order = MODULES.flatMap((module) => layout.variables.filter((variable) => variable.module === module));
    this.old = this.order.map((variable) => Buffer.alloc(variable.size));
    this.hashes = this.order.map(() => undefined);
    const largest = Math.max(...this.order.map((variable) => variable.size));
    this.common = new Uint32Array(Math.ceil(largest / 4));
    this.runs = this.order.map((variable) => Uint32Array.from(variable.runs.flatMap(([kind, offset, count]) =>
      [kind === "p" ? 100 : kind === "b" ? 101 : kind === "x" ? 102 : kind, offset, count])));
    this.words = this.order.map((variable) => variable.runs.filter(([kind]) => kind === "x")); // see hashState in gekko.c
    this.loaded = new Set();
    this.text = "";
    if (hashFile) {
      mkdirSync(dirname(hashFile), { recursive: true });
      this.file = openSync(hashFile, "w");
      this.text = JSON.stringify({ signature: layout.signature, variables: this.order.map((variable) => variable.key) }) + "\n";
    }
  }

  // Puts a variable's bytes, which are little-endian, in the common form. Returns the bytes.
  commonForm(i) {
    const { size, wasm } = this.order[i], words = Math.ceil(size / 4);
    const source = new Uint8Array(this.memory().buffer, wasm, size), runs = this.runs[i];
    const out = new Uint8Array(this.common.buffer, 0, 4 * words);
    out.fill(0);
    for (let r = 0; r < runs.length; r += 3) {
      const kind = runs[r], offset = runs[r + 1], count = runs[r + 2];
      if (kind === 1) {
        for (let at = offset; at < offset + count; at++) out[at] = source[at];
      } else if (kind === 2) {
        for (let at = offset; at < offset + 2 * count; at += 2) {
          out[at] = source[at + 1];
          out[at + 1] = source[at];
        }
      } else if (kind === 4 || kind === 102) { // 102: compare.py looks at both sides
        for (let at = offset; at < offset + 4 * count; at += 4) {
          out[at] = source[at + 3];
          out[at + 1] = source[at + 2];
          out[at + 2] = source[at + 1];
          out[at + 3] = source[at];
        }
      } else if (kind === 8) {
        for (let at = offset; at < offset + 8 * count; at += 8) for (let j = 0; j < 8; j++) out[at + j] = source[at + 7 - j];
      } else if (kind === 100) {
        for (let at = offset; at < offset + 4 * count; at += 4) out[at + 3] = source[at] | source[at + 1] | source[at + 2] | source[at + 3] ? 1 : 0;
      } else {
        // Clang fills a bit-field from the lowest bit up, MWCC from the highest bit down.
        for (let j = 0; j < count; j++) {
          const from = offset + j, to = offset + count - 1 - j;
          if (source[from >> 3] >> (from & 7) & 1) out[to >> 3] |= 0x80 >> (to & 7);
        }
      }
    }
    return out;
  }

  retrace(number, loaderState) {
    const loaded = new Set(["main"]);
    if (loaderState === 10) loaded.add("menus"); // see MENUS_RUN in state.py
    if (loaderState === 13 || loaderState === 14) loaded.add("game");
    const fresh = [...loaded].filter((module) => !this.loaded.has(module));
    this.loaded = loaded;
    if (this.file !== undefined) {
      let line = "";
      const memory = Buffer.from(this.memory().buffer);
      for (let i = 0; i < this.order.length; i++) {
        const { module, wasm, size } = this.order[i];
        if (!loaded.has(module)) continue;
        if (fresh.includes(module)) this.hashes[i] = undefined;
        if (this.hashes[i] !== undefined && this.old[i].compare(memory, wasm, wasm + size) === 0) continue;
        const common = this.commonForm(i);
        for (const [, offset, count] of this.words[i]) {
          for (let at = offset; at < offset + 4 * count; at += 4) {
            const word = memory.readUInt32LE(wasm + at);
            if (this.hashes[i] === undefined || word !== this.old[i].readUInt32LE(at)) line += ` ${i.toString(16)}+${at.toString(16)}=${word.toString(16)}`;
            common.fill(0, at, at + 4);
          }
        }
        memory.copy(this.old[i], 0, wasm, wasm + size);
        const words = Math.ceil(size / 4);
        let hash = size;
        for (let word = 0; word < words; word++) {
          hash = Math.imul(hash ^ this.common[word], 0x9E3779B1);
          hash ^= hash >>> 15;
        }
        hash >>>= 0;
        if (hash === this.hashes[i]) continue;
        this.hashes[i] = hash;
        line += ` ${i.toString(16)}:${hash.toString(16).padStart(8, "0")}`;
      }
      if (line || number % 1000 === 0) this.text += `${number}${line}\n`;
      if (this.text.length > 1 << 20) this.flush();
    }
    if (this.dumps.has(number)) {
      const variables = {};
      this.order.forEach((variable, i) => {
        if (loaded.has(variable.module)) variables[variable.key] = Buffer.from(this.commonForm(i).subarray(0, variable.size)).toString("base64");
      });
      mkdirSync(dirname(this.dumps.get(number)), { recursive: true });
      writeFileSync(this.dumps.get(number), JSON.stringify({ signature: this.layout.signature, retrace: number, variables }));
    }
  }

  flush() {
    writeSync(this.file, this.text);
    this.text = "";
  }

  close() {
    if (this.file === undefined) return;
    this.flush();
    closeSync(this.file);
  }
}
