// Wario Palace with two players, Wario against Waluigi, easy batting for one: star swings and the star in the sand.
import { match } from "./match_play.mjs";

export const ports = [0, 1];
export default match({
  seed: 1, retraces: 4200,
  setup: { captains: [10, 8], stadium: 2, innings: 4, twoPlayers: true, stars: 1, controls: [[1, 0, 0, 1], [0, 0, 0, 1]] },
  play: { skill: 0.85, stars: 0.6 },
});
