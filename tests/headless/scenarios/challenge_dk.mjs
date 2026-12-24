// Challenge with Donkey Kong: Bowser Jr.'s match, back to the map, then the shop, Lakitu and the pause menu.
import { campaign, newGame } from "./challenge_play.mjs";

export default function* (pad) {
  yield* newGame(pad, { captain: 3 });
  yield* campaign(pad, { seed: 533, retraces: 6000, quit: 0.3, easy: true, goals: { shop: 4, lakitu: 2, pause: 3, host: 2, wander: 1 } });
}
