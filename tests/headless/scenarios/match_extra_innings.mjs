// A match of one inning in which nobody swings: three strikes, a tie, extra innings, and a run by four walks that ends the match. Then the
// results, the stat book and the menus.
import { exhibition, player, Random } from "./match_play.mjs";

export const ports = [0, 1];

export default function* (pad) {
  const { game } = pad, test = () => game.screen === "MAIN_MENU" && !game.loaded("game");
  yield* exhibition(pad, { captains: [0, 11], stadium: 1, twoPlayers: true, order: 0, innings: 0, stars: 1 });
  const wild = () => game.read("game.g_Scores.Inning") >= 2;
  yield* pad.together(...ports.map((port) => player(pad, new Random(port + 1), port, test, { patient: true, stars: 0, wild: port ? undefined : wild })));
  yield* pad.wait(60);
}
