"""Scripts of controller input (tests/headless/scenarios/*.pad) for reference.py. pads.mjs reads them for run.mjs. See README.md."""

from pathlib import Path
import re
import struct

BUTTONS = {"LEFT": 0x1, "RIGHT": 0x2, "DOWN": 0x4, "UP": 0x8, "Z": 0x10, "R": 0x20, "L": 0x40,
           "A": 0x100, "B": 0x200, "X": 0x400, "Y": 0x800, "START": 0x1000}
EMPTY_PORT = bytes(10) + b"\xFF\0"  # PAD_ERR_NO_CONTROLLER
NUMBER = r"(-?\d+)"


def pad_status(text):
    """Turn "A+UP stick 10,-20 l 255" into the 12 bytes of a PADStatus, as they are before PADClamp."""
    match = re.fullmatch(rf"(\S+)(?:\s+stick\s+{NUMBER},{NUMBER})?(?:\s+c\s+{NUMBER},{NUMBER})?(?:\s+l\s+(\d+))?(?:\s+r\s+(\d+))?", text)
    if not match or (match[1] != "-" and any(name not in BUTTONS for name in match[1].split("+"))):
        raise ValueError(f"not a pad state: {text}")
    held = sum(BUTTONS[name] for name in set(match[1].split("+"))) if match[1] != "-" else 0
    return struct.pack(">H4b6B", held, *(int(value or 0) for value in match.groups()[1:]), 0, 0, 0, 0)


class Script:
    def __init__(self, path):
        self.connected, self.stop, self.events, self.allowed, self.poll = set(), None, [], [], 0
        self.state = [EMPTY_PORT] * 4
        self.card, self.damaged, self.away, self.swaps = None, [], [], []  # see cards.py
        last = 0
        for number, line in enumerate(Path(path).read_text().splitlines(), 1):
            line = line.split("#")[0].strip()
            try:
                if not line:
                    continue
                if match := re.fullmatch(r"port ([0-3]) connected", line):
                    self.connected.add(int(match[1]))
                    self.state[int(match[1])] = bytes(12)
                elif match := re.fullmatch(r"stop (\d+)", line):
                    self.stop = int(match[1])
                elif match := re.fullmatch(r"(\d+)\s+([0-3])\s+(.*)", line):
                    poll, port = int(match[1]), int(match[2])
                    if poll < max(last, 1) or port not in self.connected:
                        raise ValueError("a poll before the last one, or a port that is not connected")
                    last = poll
                    self.events.append((poll, port, pad_status(match[3])))
                elif match := re.fullmatch(r"allow (\d+)(?:-(\d+))? (\S+) .+", line):
                    self.allowed.append((int(match[1]), int(match[2] or match[1]), match[3]))
                elif match := re.fullmatch(r"card 0 out (\d+)-(\d+)", line):
                    self.away.append((int(match[1]), int(match[2])))
                elif match := re.fullmatch(r"card 0 damage (0x[\da-fA-F]+)(?: (0x[\da-fA-F]{1,2}))?", line):
                    self.damaged.append((int(match[1], 16), int(match[2] or "0xFF", 16)))
                elif match := re.fullmatch(r"card 0 swap (\d+) (\S+)", line):
                    self.swaps.append((int(match[1]), match[2]))
                elif match := re.fullmatch(r"card 0 (\S+)", line):
                    self.card = match[1]
                elif line != "title":  # the default start, and the only one
                    raise ValueError("unknown line")
            except (ValueError, struct.error) as error:
                raise SystemExit(f"{path}:{number}: {error}")
        self.events.reverse()

    def read(self):
        """The four PADStatus of the next poll and what PADRead returns: the ports that can rumble."""
        self.poll += 1
        while self.events and self.events[-1][0] <= self.poll:
            _, port, state = self.events.pop()
            self.state[port] = state
        return b"".join(self.state), sum(0x80000000 >> port for port in self.connected)
