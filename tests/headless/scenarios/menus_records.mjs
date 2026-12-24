// The records: all pages with random presses. Not more than three visits: each one leaves the 33 UI records of the
// menu's header in use, so the original runs out of them and stops when it opens the records for the fourth time.
import { roam } from "./random_menus.mjs";

export default (pad) => roam(pad, "RECORDS", { seed: 2, polls: 4500 });
