// Challenge: Bowser Jr.'s match is won, and the coins are counted on the map.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 1 });
  yield* campaign(pad, { seed: 536, retraces: 8000, easy: true, goals: { toyField: 5, wander: 5, host: 2 } });
}
