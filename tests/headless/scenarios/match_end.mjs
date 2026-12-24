// A match of one inning in Mario Stadium, two players, Diddy against Peach, to its end: the results, the stat book and the menus.
import { match } from "./match_play.mjs";

export const ports = [0, 1];
export default match({
  seed: 1, toMenu: true,
  setup: { captains: [9, 2], stadium: 0, innings: 0, stars: 1, twoPlayers: true },
  play: { skill: 0.35, stars: 0.3 },
});
