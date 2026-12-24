// The same with three controllers, all the way to the match: team management, stadium, settings and the sides of the controllers.
import { roam } from "./random_menus.mjs";

export const ports = [0, 1, 2];

export default (pad) => roam(pad, "EXHIBITION", { seed: 5, polls: 4500, ports, done: () => pad.game.loaded("game"), keys: "A:12 START:3 UP DOWN LEFT RIGHT B X Y Z R L" });
