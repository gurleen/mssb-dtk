// DK Jungle with two players, DK against Diddy: the cannons, the barrels and the Klaptraps.
import { match } from "./match_play.mjs";

export const ports = [0, 1];
export default match({
  seed: 52, retraces: 4200,
  setup: { captains: [4, 9], stadium: 4, innings: 4, order: 0, twoPlayers: true, stars: 1, controls: [[0, 0, 0, 1], [0, 0, 1, 0]] },
  play: { skill: 0.85, stars: 0.6 },
});
