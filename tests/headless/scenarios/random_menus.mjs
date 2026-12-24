// Shared by the menu scenarios, not a scenario itself: seeded random presses on the menu screens.
import { Random } from "./match_play.mjs";

const KEYS = "A:8 B:2 START:2 UP:3 DOWN:4 LEFT:3 RIGHT:4 X Y Z L R";
const weighted = (text) => text.trim().split(/\s+/).flatMap((item) => {
  const [buttons, weight] = item.split(":");
  return Array(Number(weight ?? 1)).fill(buttons);
});

// Presses random buttons until done().
//   keys   the buttons with their weights: "A:8 B:2 A+UP"
//   on     holds a button for up to this many polls. held: how often it holds one much longer
//   off    waits for up to this many polls after it
//   stick  how often it moves the stick instead
export function* presses(pad, random, done, { port = 0, keys = KEYS, on = 3, off = 14, stick = 0.15, held = 0.03 } = {}) {
  const all = weighted(keys);
  while (!done()) {
    if (random.chance(stick)) {
      const at = [random.range(-128, 127), random.range(-128, 127)];
      yield* pad.press(random.chance(0.8) ? "-" : random.pick(all), random.range(1, 20), { port, stick: at });
    } else yield* pad.press(random.pick(all), random.chance(held) ? random.range(20, 70) : random.range(1, on), { port });
    yield* pad.wait(random.range(1, off));
  }
  pad.hold("-", { port });
}

// Random presses on the screens behind one row of the main menu, for a number of polls. Back on the main menu or the title it goes in again.
//   ports   the players. The first one also uses the title and the main menu.
export function* roam(pad, row, { seed = 1, polls = 3000, ports = [0], done = () => false, ...options } = {}) {
  const { game } = pad, random = new Random(seed), others = ports.map((port) => new Random(seed * 16 + port + 1));
  let end = Infinity;
  const over = () => game.poll >= end || done();
  yield* pad.passTitle();
  end = game.poll + polls;
  for (let i = 0; !over(); i++) {
    if (game.screen === "TITLE") yield* pad.passTitle();
    else if (game.screen === "MAIN_MENU") {
      if (i % 3 === 2) yield* presses(pad, random, () => over() || game.screen !== "MAIN_MENU" || random.chance(0.05), { ...options, keys: "UP DOWN LEFT RIGHT X Y" });
      if (game.screen !== "MAIN_MENU" || over()) continue;
      yield* pad.mainMenu(Array.isArray(row) ? random.pick(row) : row);
      yield* pad.until(() => game.screen !== "MAIN_MENU", "the main menu to close");
    } else {
      const away = () => over() || ["TITLE", "MAIN_MENU"].includes(game.screen);
      yield* pad.together(...ports.map((port, j) => presses(pad, others[j], away, { ...options, port })));
    }
    yield;
  }
}
