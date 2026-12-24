// Peach Garden, one player against the CPU, Bowser against Bowser Jr., with auto fielding and auto running.
import { match } from "./match_play.mjs";

export default match({
  seed: 3, retraces: 4200,
  setup: { captains: [5, 11], stadium: 1, innings: 2, order: 1, stars: 1, controls: [[0, 1, 1, 1]] },
  play: { skill: 0.8, stars: 0.4 },
});
