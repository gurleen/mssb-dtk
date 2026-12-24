// All four controllers: only two of them have a team, and the others press buttons too.
import { roam } from "./random_menus.mjs";

export const ports = [0, 1, 2, 3];

export default (pad) => roam(pad, "EXHIBITION", { seed: 1, polls: 4500, ports, done: () => pad.game.loaded("game"), keys: "A:12 START:3 UP DOWN LEFT RIGHT B X Y Z R L" });
