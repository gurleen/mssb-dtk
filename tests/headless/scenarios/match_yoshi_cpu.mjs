// Yoshi Park again: the CPU pitches and throws to a base.
import { match } from "./match_play.mjs";

export default match({
  seed: 16, retraces: 4200,
  setup: { captains: [3, 7], stadium: 3, innings: 1, mercy: 1, stars: 1, controls: [[1, 0, 0, 0]] },
  play: { skill: 0.9, stars: 0.6 },
});
