// Shared by the match scenarios, not a scenario itself: chooses a match on the menu screens and plays it with seeded random input.

// Mulberry32: the same presses for the same seed, on every machine.
export class Random {
  constructor(seed) { this.state = seed >>> 0; }
  next() {
    let t = this.state = (this.state + 0x6D2B79F5) >>> 0;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 2 ** 32;
  }
  range(low, high) { return low + Math.floor(this.next() * (high - low + 1)); }
  chance(p) { return this.next() < p; }
  pick(list) { return list[this.range(0, list.length - 1)]; }
}

const read = (game, path) => game.read(path);

// Moves a cursor on a menu screen until test() is true. aside: another button for every seventh press, to change the row of a grid. With two players each uses its own port.
function* moveUntil(pad, button, test, what, port = 0, aside) {
  for (let i = 0; !test(); i++) {
    if (i > 60) throw new Error(`${button} does not lead to ${what}; ${pad.game.status()}`);
    yield* pad.tap(i % 7 === 6 && aside ? aside : button, { port, on: 2, off: 14 });
  }
}

// From the main menu's Exhibition row to the match. All choices are made on the screens.
//   captains  0 to 11 in the order of mapCaptainCursorPositionToCharID (character_select.c): Mario, Luigi, Peach, Yoshi, DK, Bowser,
//             Daisy, Birdo, Waluigi, Diddy, Wario, Bowser Jr. The second player's cursor starts on Luigi, so the first cannot take him.
//   stadium   a row of cursorToStadIDMapping: 0 Mario Stadium, 1 Peach Garden, 2 Wario Palace, 3 Yoshi Park, 4 DK Jungle
//   order, stars, innings, mercy   the values of GAME_SETTING in game_settings_screen.h; innings = value * 2 + 1
//   controls  for each player, the values of CONTROL_OPTION: easy batting, auto fielding, auto running, drop spot
export function* exhibition(pad, { captains = [0, 1], stadium = 0, order, stars, innings, mercy, controls = [], twoPlayers = false,
  onCharacters, onTeams } = {}) {
  const { game } = pad;
  yield* pad.passTitle();
  yield* pad.mainMenu("EXHIBITION");
  yield* pad.screen("CAPTAIN_SELECT", 2);
  yield* pad.wait(40);
  if (twoPlayers) {
    yield* pad.tapUntil("A", () => read(game, "main.g_MatchInfo.player2Ind2") !== 0, { port: 1, on: 2, off: 10, what: "the second player" });
    yield* pad.wait(40);
  }
  for (const team of [0, 1]) {
    const port = twoPlayers ? team : 0;
    yield* moveUntil(pad, "RIGHT", () => read(game, `menus.menuCursors.captain[${team}]`) === captains[team], `captain ${captains[team]}`, port, "DOWN");
    yield* pad.wait(20);
    yield* pad.tapUntil("A", () => game.screen !== "CAPTAIN_SELECT" || read(game, `menus.capSelectState.captainLocked[${team}]`) !== 0, { port, off: 14 });
    yield* pad.wait(20);
  }
  yield* pad.tapUntil("A", () => game.screen === "CHARACTER_SELECT", { off: 20 });
  yield* pad.wait(60);
  if (onCharacters) yield* onCharacters(pad);
  for (let i = 0; game.screen !== "TEAM_MANAGEMENT"; i++) {
    if (i > 80) throw new Error(`the teams are not complete; ${game.status()}`);
    yield* pad.tap(i % 3 === 2 ? "START" : "A", { off: 20 });
    if (twoPlayers && game.screen === "CHARACTER_SELECT") yield* pad.tap("A", { port: 1, off: 10 });
  }
  yield* pad.wait(40);
  if (onTeams) yield* onTeams(pad);
  for (let i = 0; game.screen !== "STADIUM_SELECT"; i++) {
    if (i > 40) throw new Error(`the line-ups are not accepted; ${game.status()}`);
    yield* pad.tap("A", { port: twoPlayers ? i % 2 : 0, off: 25 });
  }
  yield* pad.wait(30);
  yield* moveUntil(pad, "RIGHT", () => read(game, "menus.menuCursors.stadium") === stadium, `stadium ${stadium}`);
  yield* pad.wait(20);
  yield* pad.tapUntil("A", () => game.screen === "GAME_SETTINGS", { off: 30 });
  yield* settings(pad, { order, stars, innings, mercy, controls });
  yield* pad.tapUntil("A", () => game.loaded("game"), { off: 30, what: "the match" });
}

function* settings(pad, { order, stars, innings, mercy, controls }) {
  const { game } = pad, row = () => read(game, "main.gameSettings.cursor[0]");
  yield* pad.until(() => read(game, "main.gameSettings.step") === 2, "the settings");
  yield* pad.wait(20);
  for (const [index, value] of [[1, order], [2, stars], [3, innings], [4, mercy]]) {
    if (value === undefined) continue;
    yield* moveUntil(pad, "DOWN", () => row() === index, `setting ${index}`);
    yield* moveUntil(pad, "RIGHT", () => read(game, `main.gameSettings.value[${index}]`) === value, `value ${value} of setting ${index}`);
  }
  if (controls.length) {
    yield* pad.tapUntil("R", () => read(game, "main.gameSettings.page") === 1, { off: 20 });
    yield* pad.wait(20);
    for (const [port, options] of controls.entries()) {
      for (const [index, value] of options.entries()) {
        yield* moveUntil(pad, "DOWN", () => read(game, `main.gameSettings.cursor[${port}]`) === index, `option ${index}`, port);
        const now = () => read(game, `main.gameSettings.control[${port}][${index}]`);
        if (now() !== value) yield* pad.tap(index === 3 ? (value ? "LEFT" : "RIGHT") : value ? "RIGHT" : "LEFT", { port, off: 14 });
        if (now() !== value) throw new Error(`option ${index} of player ${port} stays ${now()}`);
      }
    }
    yield* pad.tapUntil("B", () => read(game, "main.gameSettings.page") === 0, { off: 20 });
    yield* pad.wait(20);
  }
  yield* moveUntil(pad, "DOWN", () => row() === 0, "Start");
}

const stick = (random, size = 100) => {
  const angle = random.next() * 2 * Math.PI, length = size * Math.sqrt(random.next());
  return [Math.round(Math.cos(angle) * length), Math.round(Math.sin(angle) * length)];
};

// One player, for as long as test() is false. What the player does depends on the state of the match, so that pitches are
// thrown, balls are hit and the fielders and runners move.
//   skill  how often the bat swings when the ball is near. The rest of the time it swings whenever.
//   pause  how often a play starts with the pause menu
//   lazy   leaves the fielders alone, so that the others score
//   patient  never swings
//   wild     a test: throws the pitches past the plate while it is true, which makes a walk of a patient batter
export function* player(pad, random, port, test, { skill = 0.8, pause = 0, stars = 0.35, swing = [3, 4, 5, 6, 7, 8], lazy = false, patient = false, wild = () => false } = {}) {
  const { game } = pad, more = (values = {}) => ({ port, ...values });
  let book = false; // whether it has been in the stat book
  while (!test()) {
    const status = game.gameStatus;
    if (!game.loaded("game")) {
      yield* pad.press(random.pick(["A", "A", "START"]), 2, more());
      yield* pad.wait(random.range(8, 30));
    } else if (status === "PAUSED") {
      yield* pad.press(random.pick(["A", "A", "DOWN", "DOWN", "UP", "LEFT", "RIGHT", "B", "R", "L", "Z", "X", "Y"]), 2, more());
      yield* pad.wait(random.range(4, 16));
    } else if (status === "MVP_END_GAME" && read(game, "game.g_GameLogic.gameStatusStep") === 7 && !book) { // MVP_END_GAME_STEP_SCOREBOARD
      if (read(game, "game.pauseControl.cursor") === 0) yield* pad.tap("RIGHT", more({ on: 2, off: 6 }));
      else {
        yield* pad.tap("A", more({ on: 2, off: 50 }));
        for (let i = 0; i < 24; i++) yield* pad.tap(random.pick(["R", "L", "DOWN", "DOWN", "UP", "RIGHT", "LEFT"]), more({ on: random.pick([2, 2, 16]), off: random.range(4, 40) }));
        yield* pad.tap("B", more({ on: 2, off: 40 }));
        book = true;
      }
    } else if (status === "MVP_END_GAME") {
      yield* pad.press(random.pick(["LEFT", "LEFT", "A", "B"]), 2, more());
      yield* pad.wait(random.range(4, 16));
    } else if (status === "AT_BAT" || status === "LIVE_BALL") {
      const batting = read(game, "game.g_GameLogic.teamBatting"), fielding = read(game, "game.g_GameLogic.teamFielding");
      const mine = (team) => read(game, `game.g_GameLogic.teamPort[${team}]`) === port && !read(game, `game.g_GameLogic.teamIsCPU[${team}]`);
      if (status === "AT_BAT" && pause && random.chance(pause)) yield* pad.press("START", 2, more());
      if (status === "AT_BAT" && mine(batting) && patient) yield* pad.wait(5);
      else if (status === "AT_BAT" && mine(batting)) yield* bat(pad, random, more, test, { skill, stars, swing });
      else if (status === "AT_BAT" && mine(fielding)) yield* pitch(pad, random, more, test, { stars, wild });
      else if (mine(fielding) && !lazy) yield* field(pad, random, more);
      else if (mine(batting)) yield* run(pad, random, more);
      else yield* pad.wait(5);
      yield;
    } else {
      yield* pad.wait(random.range(5, 30));
      if (random.chance(0.6)) yield* pad.press(random.pick(["A", "A", "A", "START", "B", "RIGHT", "LEFT", "R", "UP"]), 2, more());
      else yield;
    }
  }
  pad.hold("-", { port });
}

function* bat(pad, random, more, test, { skill, stars, swing }) {
  const { game } = pad, frames = () => read(game, "game.g_Pitcher.framesUntilBallReachesBatterZ");
  const over = () => game.gameStatus !== "AT_BAT" || test(), waiting = () => read(game, "game.g_Pitcher.pitcherActionState") < 2;
  const kind = random.next(), star = random.chance(stars), charge = kind < 0.4, bunt = kind > 0.9, held = more({ r: star ? 200 : 0 });
  yield* pad.press("-", random.range(2, 12), more({ stick: stick(random) }));
  if (random.chance(0.25)) yield* pad.press(random.pick(["Y", "X", "Y+RIGHT", "Y+UP", "X+LEFT"]), random.range(2, 8), more()); // steal
  while (waiting() && !over()) yield;
  if (random.chance(0.2)) yield* pad.press("Y", 3, more()); // steal
  if (bunt) {
    while (frames() !== 0 && !over() && !waiting()) yield* pad.press("B", 4, more({ stick: stick(random, 60) }));
    return;
  }
  if (charge) pad.hold(star ? "A+R" : "A", held);
  // A swing that starts this many frames before the ball arrives can meet it.
  const at = random.chance(skill) ? random.pick(swing) : random.range(0, 40);
  while (!(read(game, "game.g_Pitcher.pitcherActionState") === 3 && read(game, "game.g_Ball.pitchHangtimeCounter") > 0 && frames() <= at) && !over() && !waiting()) yield;
  if (charge) {
    pad.hold(star ? "R" : "-", more({ stick: stick(random), r: star ? 200 : 0 }));
    yield* pad.wait(6);
  } else yield* pad.press(star ? "A+R" : "A", random.range(2, 6), more({ stick: stick(random), r: star ? 200 : 0 }));
  pad.hold("-", more());
  while (!waiting() && !over()) yield;
}

function* pitch(pad, random, more, test, { stars, wild }) {
  const { game } = pad, state = () => read(game, "game.g_Pitcher.pitcherActionState");
  const over = () => game.gameStatus !== "AT_BAT" || test();
  if (wild()) {
    if (state() !== 1) return;
    const side = read(game, "game.g_BallsStrikesOuts.strikes") % 2 ? 127 : -127; // the other side after a strike
    yield* pad.press("-", 50, more({ stick: [side, 0] }));
    yield* pad.press("A", 3, more({ stick: [side, 0] }));
    while (state() >= 2 && state() < 4 && !over()) yield* pad.press("-", 5, more({ stick: [side, 0] }));
    return;
  }
  yield* pad.press("-", random.range(3, 16), more({ stick: stick(random) }));
  if (random.chance(0.1)) { // to a base
    yield* pad.press(random.pick(["B+RIGHT", "B+UP", "B+LEFT"]), 3, more());
    yield* pad.wait(random.range(5, 40));
    return;
  }
  const buttons = random.chance(stars) ? "A+R" : random.pick(["A", "A", "A+DOWN", "A+L"]);
  yield* pad.press(buttons, random.pick([2, 3, 10, 25, 45]), more({ stick: stick(random), r: buttons === "A+R" ? 200 : 0 }));
  while (state() >= 2 && state() < 4 && !over()) yield* pad.press("-", random.range(5, 20), more({ stick: stick(random, 127) }));
}

function* field(pad, random, more) {
  const { game } = pad;
  const to = stick(random, 127);
  const buttons = random.pick(["-", "-", "-", "B", "B", "A", "A+RIGHT", "A+UP", "A+LEFT", "A+DOWN", "A+L", "L", "X", "Y", "Z"]);
  yield* pad.press(buttons, random.range(1, 14), more({ stick: buttons.includes("+") ? [0, 0] : to }));
  yield* pad.press("-", random.range(1, 25), more({ stick: random.chance(0.7) ? to : [0, 0] }));
}

function* run(pad, random, more) {
  yield* pad.press(random.pick(["-", "-", "Y", "Y", "Y", "X", "A", "B", "Y+RIGHT", "Y+UP", "X+LEFT", "Y+LEFT", "L", "R", "Z"]), random.range(1, 20), more({ stick: random.chance(0.5) ? stick(random) : [0, 0] }));
  yield* pad.wait(random.range(1, 25));
}

// A driver: chooses a match (setup, see exhibition) and plays it (play, see player) for so many retraces, or to the main menu.
export function match({ seed, setup, play, retraces = Infinity, toMenu = false }) {
  return function* (pad) {
    yield* exhibition(pad, setup);
    const { game } = pad, end = game.retrace + retraces, test = () => game.retrace >= end || (toMenu && game.screen === "MAIN_MENU");
    yield* pad.together(...(setup.twoPlayers ? [0, 1] : [0]).map((port) => player(pad, new Random(seed * 7 + port), port, test, play)));
  };
}
