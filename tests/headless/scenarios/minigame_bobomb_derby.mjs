// Bob-omb Derby alone: loses once, tries again, wins, and goes on with the difficulty that this unlocks.
import { chooseRow, instructions, minigame, playMinigame, playRandomly, playWell } from "./minigame_play.mjs";
export default function* (pad) {
  yield* minigame(pad, "BOBOMB_DERBY", { seed: 1, play: playRandomly });
  yield* chooseRow(pad, 0);
  yield* playMinigame(pad, [0], 7, playWell);
  yield* chooseRow(pad, 0);
  yield* instructions(pad);
  yield* pad.wait(400);
}
