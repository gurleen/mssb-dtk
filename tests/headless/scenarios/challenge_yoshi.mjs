// Challenge with Yoshi: a match against a captain.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 4 });
  yield* campaign(pad, { seed: 504, retraces: 6500 });
}
