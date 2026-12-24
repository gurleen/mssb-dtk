// Yoshi Park, one player against the CPU, Yoshi against Birdo, the mercy rule and easy batting on: a home run.
import { match } from "./match_play.mjs";

export default match({
  seed: 11, retraces: 4200,
  setup: { captains: [3, 7], stadium: 3, innings: 1, mercy: 1, stars: 1, controls: [[1, 0, 0, 0]] },
  play: { skill: 0.9, stars: 0.6 },
});
