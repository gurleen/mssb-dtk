// Mario Stadium with two players: Mario against Luigi.
import { match } from "./match_play.mjs";

export const ports = [0, 1];
export default match({
  seed: 51, retraces: 4200,
  setup: { captains: [0, 1], stadium: 0, innings: 4, twoPlayers: true, stars: 1 },
  play: { skill: 0.85, stars: 0.5 },
});
