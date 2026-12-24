// Challenge with Mario: the map, then a match against a captain, with everything on automatic.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 0 });
  yield* campaign(pad, { seed: 500, retraces: 4000, easy: true });
}
