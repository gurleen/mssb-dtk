// Challenge with Wario: the map, the team screens with their Z menu, then a match against a captain.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 2 });
  yield* campaign(pad, { seed: 527, retraces: 5000, quit: 0.3, easy: true });
}
