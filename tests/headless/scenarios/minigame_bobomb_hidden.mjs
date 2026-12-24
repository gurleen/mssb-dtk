// Bob-omb Derby for points (the fourth difficulty), and the hidden screen that Z, Y and B open at the results.
import { chooseCharacters, chooseMinigame, finished, instructions, playWell, randomNumbers, results, unlocked } from "./minigame_play.mjs";
export const { card, damage } = unlocked;
export default function* (pad) {
  const { game } = pad, random = randomNumbers(3);
  yield* pad.passTitle();
  yield* pad.mainMenu("MINIGAMES");
  yield* chooseMinigame(pad, "BOBOMB_DERBY");
  yield* chooseCharacters(pad, random, { difficulty: 3 });
  yield* instructions(pad);
  yield* playWell(pad, 0, random, () => finished(pad));
  yield* pad.until(() => { pad.hold("Z+Y+B"); return game.read("game.g_GameLogic.gameStatusStep") === 7; }, "the hidden screen", 2000);
  pad.hold("-");
  yield* pad.wait(200);
  yield* pad.press("B");
  yield* results(pad);
}
