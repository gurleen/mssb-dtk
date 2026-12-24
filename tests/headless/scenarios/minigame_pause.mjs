// The pause menu of a minigame, each row: goes on, both kinds of help, starts again, and leaves for the list of minigames.
import { chooseCharacters, chooseMinigame, chooseRow, instructions, playRandomly, randomNumbers } from "./minigame_play.mjs";
export default function* (pad) {
  const { game } = pad, random = randomNumbers(9), state = () => game.read("game.pauseControl.state");
  yield* pad.passTitle();
  yield* pad.mainMenu("MINIGAMES");
  yield* chooseMinigame(pad, "PIRANHA_PANIC");
  yield* chooseCharacters(pad, random);
  yield* instructions(pad);
  for (const row of [0, 2, 3, 1, 4]) {
    const end = game.poll + 500;
    yield* playRandomly(pad, 0, random, () => game.poll > end);
    yield* pad.tapUntil("START", () => game.read("game.g_Minigame.pauseInd") === 1, { off: 30 });
    yield* pad.until(() => state() === 3, "the pause menu", 300);
    yield* chooseRow(pad, row);
    yield* pad.wait(80);
    if (row === 2 || row === 3) {
      yield* pad.tap("RIGHT LEFT R L", { off: 30 });
      yield* pad.tapUntil("B", () => state() === 3, { off: 40 });
      yield* chooseRow(pad, 0);
    }
  }
  yield* pad.until(() => game.gameStatus === "MINIGAME_SELECT", "the list of minigames");
  yield* pad.wait(100);
}
