// Scripts of controller input (tests/headless/scenarios/*.pad) for run.mjs. pads.py reads them for reference.py. See README.md.

import { readFileSync } from "node:fs";

export const BUTTONS = { LEFT: 0x1, RIGHT: 0x2, DOWN: 0x4, UP: 0x8, Z: 0x10, R: 0x20, L: 0x40, A: 0x100, B: 0x200, X: 0x400, Y: 0x800, START: 0x1000 };
export const REST = { buttons: 0, stick: [0, 0], c: [0, 0], l: 0, r: 0 };

const STATE = /^(\S+)(?:\s+stick\s+(-?\d+),(-?\d+))?(?:\s+c\s+(-?\d+),(-?\d+))?(?:\s+l\s+(\d+))?(?:\s+r\s+(\d+))?$/;

export function buttonBits(names) {
  return names === "-" || names === "" ? 0 : names.split("+").reduce((bits, name) => {
    if (!(name in BUTTONS)) throw new Error(`there is no button ${name}`);
    return bits | BUTTONS[name];
  }, 0);
}

// "A+UP stick 10,-20 l 255" as { buttons, stick, c, l, r }.
export function parseState(text) {
  const match = STATE.exec(text);
  if (!match) throw new Error(`not a pad state: ${text}`);
  const [x, y, cx, cy, l, r] = match.slice(2).map((value) => Number(value ?? 0));
  if ([x, y, cx, cy].some((v) => v < -128 || v > 127) || l > 255 || r > 255) throw new Error(`out of range: ${text}`);
  return { buttons: buttonBits(match[1]), stick: [x, y], c: [cx, cy], l, r };
}

export function formatState({ buttons, stick, c, l, r }) {
  let text = Object.keys(BUTTONS).filter((name) => buttons & BUTTONS[name]).join("+") || "-";
  if (stick[0] || stick[1]) text += ` stick ${stick}`;
  if (c[0] || c[1]) text += ` c ${c}`;
  if (l) text += ` l ${l}`;
  if (r) text += ` r ${r}`;
  return text;
}

// A source of input has connected (port numbers), stop (a retrace or undefined) and read(), which gives four states for the next poll.
export class Script {
  connected = [];
  states = [REST, REST, REST, REST];
  poll = 0;
  events = [];
  damaged = []; // see cards.mjs
  away = [];
  swaps = [];

  constructor(path) {
    let last = 1;
    readFileSync(path, "utf8").split("\n").forEach((line, index) => {
      line = line.replace(/#.*/, "").trim();
      let match;
      try {
        if (!line || line === "title") return; // title: the default start, and the only one
        if (/^allow \d+(-\d+)? \S+ .+/.test(line)) return; // for scenarios.py
        if ((match = /^port ([0-3]) connected$/.exec(line))) this.connected.push(Number(match[1]));
        else if ((match = /^stop (\d+)$/.exec(line))) this.stop = Number(match[1]);
        else if ((match = /^card 0 out (\d+)-(\d+)$/.exec(line))) this.away.push([Number(match[1]), Number(match[2])]);
        else if ((match = /^card 0 damage (0x[\da-fA-F]+)(?: (0x[\da-fA-F]{1,2}))?$/.exec(line))) this.damaged.push([Number(match[1]), Number(match[2] ?? 0xff)]);
        else if ((match = /^card 0 swap (\d+) (\S+)$/.exec(line))) this.swaps.push([Number(match[1]), match[2]]);
        else if ((match = /^card 0 (\S+)$/.exec(line))) this.card = match[1];
        else if ((match = /^(\d+)\s+([0-3])\s+(.*)$/.exec(line))) {
          const event = { poll: Number(match[1]), port: Number(match[2]), state: parseState(match[3]) };
          if (event.poll < last || !this.connected.includes(event.port)) throw new Error("a poll before the last one, or a port that is not connected");
          last = event.poll;
          this.events.push(event);
        } else throw new Error("unknown line");
      } catch (error) {
        throw new Error(`${path}:${index + 1}: ${error.message}`);
      }
    });
    this.next = 0;
  }

  read() {
    this.poll++;
    for (; this.next < this.events.length && this.events[this.next].poll <= this.poll; this.next++) {
      this.states[this.events[this.next].port] = this.events[this.next].state;
    }
    return this.states;
  }
}

// Writes a source's input to memory as four PADStatus, and returns what PADRead returns.
export function writePads(view, address, connected, states) {
  let motors = 0;
  for (const port of connected) {
    const { buttons, stick, c, l, r } = states[port], at = address + 12 * port;
    view.setUint16(at, buttons, true);
    [...stick, ...c].forEach((value, i) => view.setInt8(at + 2 + i, value));
    view.setUint8(at + 6, l);
    view.setUint8(at + 7, r);
    view.setInt8(at + 10, 0);
    motors |= 0x80000000 >>> port;
  }
  return motors >>> 0;
}
