// Peach Garden with two players, Peach against Daisy: the first runs by itself and fields by hand, the second the other way round.
import { match } from "./match_play.mjs";

export const ports = [0, 1];
export default match({
  seed: 46, retraces: 4200,
  setup: { captains: [2, 6], stadium: 1, innings: 4, twoPlayers: true, stars: 1, order: 0, controls: [[0, 0, 1, 1], [0, 1, 0, 0]] },
  play: { skill: 0.85, stars: 0.6 },
});
