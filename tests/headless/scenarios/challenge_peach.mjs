// Challenge with Peach: a minigame on the map, then back to the map and on to a captain's match.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 1 });
  yield* campaign(pad, { seed: 501, retraces: 7000, quit: 0.3 });
}
