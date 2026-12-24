// The first two minigames of Mario Grand Prix with the standings after each. A save has unlocked it.
import { chooseCharacters, chooseMinigame, grandPrix, randomNumbers, unlocked } from "./minigame_play.mjs";
export const { card, damage } = unlocked;
export default function* (pad) {
  const random = randomNumbers(1);
  yield* pad.passTitle();
  yield* pad.mainMenu("MINIGAMES");
  yield* chooseMinigame(pad, "MARIO_GRAND_PRIX");
  yield* chooseCharacters(pad, random, { strength: () => random.below(4) });
  yield* grandPrix(pad, random, { rounds: 2 });
}
