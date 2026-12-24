// Helpers for the drivers of the minigames, Toy Field and Practice. Not a scenario.

// A small generator of random numbers (mulberry32), so that a driver plays the same each time.
export function randomNumbers(seed) {
  let state = seed >>> 0;
  const next = () => {
    state = (state + 0x6D2B79F5) >>> 0;
    let t = state;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  const below = (n) => Math.floor(next() * n);
  return { next, below, pick: (list) => list[below(list.length)], chance: (p) => next() < p };
}

// A card for scenarios that need Star Dash, Mario Grand Prix or a difficulty that is still locked: the save of card_options with
// minigameUnlockLevel 2 and minigameUnlockedDifficulty 3 for the six minigames, and the checksum to match. A player gets there
// by finishing Challenge and winning every minigame at three difficulties. Pairs of an offset and the bits to change.
export const unlocked = {
  card: "build/reference/cards/card_options.raw",
  damage: [[0xD044, 0xAE], [0xD045, 0xF9], [0xD5E4, 2], ...[0, 1, 2, 3, 4, 5].map((i) => [0xD5E5 + i, 3])],
};

// Holds random buttons and sticks until test() is true. style.buttons: what to choose from. style.idle: how often to press nothing.
export function* playRandomly(pad, port, random, test, { buttons = ["A", "A", "B", "X", "Y", "R", "L", "Z", "A+B"], idle = 0.35, longest = 24, stick = 0.8 } = {}) {
  while (!test()) {
    const more = { port };
    if (random.chance(stick)) {
      const angle = random.next() * 2 * Math.PI, size = random.chance(0.8) ? 90 : 45;
      more.stick = [Math.round(Math.cos(angle) * size), Math.round(Math.sin(angle) * size)];
    }
    if (random.chance(0.05)) more.c = [random.below(200) - 100, random.below(200) - 100];
    if (random.chance(0.05)) more[random.pick(["l", "r"])] = 60 + random.below(196);
    pad.hold(random.chance(idle) ? "-" : random.pick(buttons), more);
    for (let i = 1 + random.below(longest); i > 0 && !test(); i--) yield;
  }
  pad.hold("-", { port });
}

// ---- Playing with some skill, for the turns and prizes that random presses hardly ever reach

// What the player in this slot holds in this frame, as [buttons]. One function for each minigame; memory is an object of its own.
const SKILLS = {
  // Holds A from the windup on, and lets go when the ball is there.
  BOBOMB_DERBY(pad, slot, random, memory) {
    const { game } = pad, pitcher = (member) => game.read(`game.g_Pitcher.${member}`), state = pitcher("pitcherActionState");
    if (read(pad, "rosterID") !== slot || state < 2 || state > 3) {
      memory.start = undefined;
      return "-";
    }
    memory.start ??= random.below(40);
    memory.lead ??= 6;
    if (state === 2) {
      memory.lead = 5 + random.below(3) + (random.chance(0.15) ? random.below(7) - 3 : 0);
      return pitcher("windupCountdownUntilBallReleased") <= memory.start ? "A" : "-";
    }
    return game.read("game.g_Ball.pitchHangtimeCounter") < pitcher("frameWhenUnhittable") - memory.lead ? "A" : "-";
  },
  // Swings high, level or low when the ball is there.
  BARREL_BATTER(pad, slot, random, memory) {
    const pitcher = (member) => pad.game.read(`game.g_Pitcher.${member}`);
    if (read(pad, "rosterID") !== slot || pitcher("pitcherActionState") !== 3) {
      memory.lead = 6 + random.below(5) - 2;
      memory.way = random.pick(["", "+UP", "+DOWN"]);
      memory.held = 0;
      return "-";
    }
    if (pitcher("framesUntilBallReachesBatterZ") > memory.lead) return "-";
    return memory.held++ === 0 ? "A" : "A" + memory.way;
  },
  // Throws as hard as the walls up to the next note block need.
  WALLBALL(pad, slot, random, memory) {
    const pitcher = (member) => pad.game.read(`game.g_Pitcher.${member}`);
    if (read(pad, "minigamePlayerSelectedOrder") !== slot || memory.wait === undefined || memory.done > 60 && pitcher("pitcherActionState") < 2) {
      memory.wait = 70 + random.below(20);
      memory.done = 0;
      return "-";
    }
    if (memory.done) {
      memory.done++;
      return "-";
    }
    if (memory.wait-- > 0) return "-";
    if (memory.wait === -1) {
      memory.power = 0;
      for (let i = 0; i < 7; i++) {
        const wall = read(pad, `wallIndexTracker[${i}]`);
        memory.power += read(pad, `wallBallWalls[${wall}].strength`);
        if (read(pad, `wallBallWalls[${wall}].kind`) === 2) break;
      }
      if (random.chance(0.1)) memory.power += random.below(30) - 10;
      return "A";
    }
    if (memory.wait < -5 && pitcher("framesAHeldForChargePitches") === 0) {
      const charged = 1 - pitcher("windupCountdownUntilBallReleased") / pitcher("chargePitchWindupFrames");
      if (30 + 93 * charged >= memory.power) memory.done = 1;
    }
    return memory.done || memory.wait < -300 && (memory.done = 1) ? "-" : "A";
  },
  // Runs (Y on, X back, B faster), and stops before the Chain Chomp jumps.
  CHAINCHOMP_SPRINT(pad, slot, random, memory) {
    const runner = (member) => pad.game.read(`game.g_Runners[${slot}].${member}`), chomp = (member) => read(pad, `ccs.${member}`);
    const danger = chomp("chompState") !== 0 && chomp("chompState") !== 4 || chomp("chompWaitFrames") - chomp("chompStateTimer") <= (memory.lead ??= 30);
    if (pad.game.poll % 2) return "-";
    const way = runner("runningDirectionCode");
    if (danger) return way === 1 ? "X" : way === 0 ? "-" : "Y";
    if (random.chance(0.01)) memory.lead = 20 + random.below(20);
    if (random.chance(0.004)) return "X";
    return way === 0 ? "Y" : random.chance(0.5) ? "B" : "-";
  },
  // Throws at a plant of the ball's colour, a bomb at a player too, and ducks now and then.
  PIRANHA_PANIC(pad, slot, random, memory) {
    if (memory.duck > 0) return memory.duck-- > 8 ? "DOWN" : "-";
    if (pad.game.poll % 2 || random.chance(0.5)) return "-";
    const ball = read(pad, `pP_heldBalls[${slot}][0]`), kind = ball < 0 ? -1 : read(pad, `pP_ballKind[${ball}]`);
    if (kind < 0) return "-";
    for (const [i, way] of [[0, "RIGHT"], [1, "UP"], [2, "LEFT"]]) {
      const plant = read(pad, `pP_spawners[${i}].kind`);
      if (read(pad, `pP_spawners[${i}].mode`) === 2 && (kind === plant || kind === 5 || plant === 4)) return "A+" + way;
    }
    if (random.chance(0.05)) memory.duck = 20 + random.below(40);
    return random.chance(0.05) ? "B" : random.chance(0.02) ? random.pick(["A+RIGHT", "A+UP", "A+LEFT"]) : "-";
  },
};

// Plays the minigame for a port until test() is true.
export function* playWell(pad, port, random, test) {
  const memory = {};
  for (; !test(); yield) {
    const slot = [0, 1, 2, 3].find((i) => read(pad, `playerSlots.characterIndex[${i}]`) === port);
    pad.hold(pad.game.gameStatus === "AT_BAT" || pad.game.gameStatus === "LIVE_BALL" ? SKILLS[pad.game.minigame](pad, slot, random, memory) : random.chance(0.02) ? "A" : "-", { port });
  }
  pad.hold("-", { port });
}

const GAMES = ["BOBOMB_DERBY", "WALLBALL", "CHAINCHOMP_SPRINT", "PIRANHA_PANIC", "BARREL_BATTER", "STAR_DASH", "MARIO_GRAND_PRIX"]; // the order in the menu
const PICK = 0, COUNT = 1, OPPONENTS = 3, STRENGTH = 4, DIFFICULTY = 5, DONE = 7; // MINIGAME_CHAR_SELECT_STATE
const read = (pad, member) => pad.game.read(`game.g_Minigame.${member}`);
const step = (pad) => pad.game.read("game.g_GameLogic.gameStatusStep");

export function* atStatus(pad, status, at, limit) {
  yield* pad.until(() => pad.game.loaded("game") && pad.game.gameStatus === status && (at === undefined || step(pad) === at), `${status}, step ${at}`, limit);
}

// From the main menu to the list of minigames, and there to one of them.
export function* chooseMinigame(pad, name) {
  yield* atStatus(pad, "MINIGAME_SELECT", 2);
  for (const wanted = GAMES.indexOf(name); read(pad, "selectMenuCursor") !== wanted;) {
    yield* pad.tap(read(pad, "selectMenuCursor") < wanted ? "RIGHT" : "LEFT", { off: 20 });
  }
  yield* pad.tapUntil("A", () => pad.game.gameStatus !== "MINIGAME_SELECT");
}

// Picks characters for the players and their opponents, and goes on to the instructions.
//   players: the ports that join. moves: how far a cursor wanders. difficulty: for one player. extra: how many opponents more than needed.
//   strength: how often to press down for each opponent (0 to 3).
export function* chooseCharacters(pad, random, { players = [0], moves = 4, difficulty = 0, extra = 0, strength = () => 0 } = {}) {
  const { game } = pad, state = () => read(pad, "charSelectState");
  const over = () => game.gameStatus !== "TOY_STADIUM_CHARACTER_SELECT" || step(pad) > 2 || state() >= DONE;
  yield* atStatus(pad, "TOY_STADIUM_CHARACTER_SELECT", 2);
  yield* pad.wait(32);
  for (const port of players.slice(1)) yield* pad.tap("A", { port });
  const confirmed = (slot) => read(pad, `selectSlots[${slot}].confirmedInd`) === 1;
  const wander = function* (port, count) {
    for (let i = 0; i < count; i++) yield* pad.tap(random.pick(["LEFT", "RIGHT", "UP", "DOWN", "RIGHT", "X"]), { port, off: 6 });
  };
  const choose = function* (port) {
    yield* wander(port, moves);
    for (let i = 0; !confirmed(port) && state() === PICK; i++) {
      if (i % 5 === 4) yield* wander(port, 1); // the random and handedness fields below the characters are no choice
      yield* pad.tap("A", { port, off: 14 });
    }
  };
  yield* pad.together(...players.map(choose));
  let chosen = -1;
  for (let i = 0; !over(); i++) {
    if (i > 400) throw new Error(`the driver does not get past the characters; ${game.status()}`);
    if (state() === DIFFICULTY) {
      yield* pad.wait(32);
      while (state() === DIFFICULTY && read(pad, "selectedDifficulty") !== difficulty) {
        const old = read(pad, "selectedDifficulty");
        yield* pad.tap(old < difficulty ? "RIGHT" : "LEFT");
        if (read(pad, "selectedDifficulty") === old) throw new Error(`difficulty ${difficulty} is locked`);
      }
      yield* pad.tap("A");
    } else if (state() === COUNT) {
      if (chosen < 0) for (chosen = 0; chosen < extra; chosen++) yield* pad.tap("DOWN");
      yield* pad.tap("A", { off: 20 });
    } else if (state() === OPPONENTS) {
      yield* pad.wait(46);
      yield* wander(0, random.below(moves + 1));
      yield* pad.tap("A", { off: 14 });
    } else if (state() === STRENGTH) {
      yield* pad.wait(42);
      const slot = read(pad, "charSelectOpponentSlot");
      for (let j = strength(slot); j > 0; j--) yield* pad.tap("DOWN");
      yield* pad.tap("A");
    } else yield;
  }
}

// Reads the instructions (some pages of them) and starts. innings: the row to choose in Toy Field: 0 to 4 for 1, 3, 5, 7 and 9.
export function* instructions(pad, { pages = 0, innings } = {}) {
  yield* atStatus(pad, "MINIGAME_READY", 8);
  yield* pad.until(() => pad.game.read("main.sceneTransition.done") !== 0, "the instructions");
  yield* pad.wait(4);
  if (pages) {
    yield* pad.tap("R", { off: 40 });
    for (let i = 1; i < pages; i++) yield* pad.tap(i % 3 ? "RIGHT" : "LEFT", { off: 30 });
    yield* pad.tap("B", { off: 40 });
  }
  if (innings !== undefined) {
    yield* pad.tap("DOWN");
    while (read(pad, "toyField_inningOptions[0]") !== innings) yield* pad.tap(read(pad, "toyField_inningOptions[0]") > innings ? "LEFT" : "RIGHT");
    yield* pad.tap("UP");
  }
  yield* pad.tapUntil("A", () => pad.game.gameStatus !== "MINIGAME_READY" || read(pad, "helpMenuResult") !== 0);
}

export const finished = (pad) => ["MVP_END_GAME", "0x24", "MINIGAME_POST_MENU", "0x26", "0x27"].includes(pad.game.gameStatus);

// From the end of the game over the results to the menu that comes after it.
export function* results(pad) {
  yield* pad.tapUntil("A", () => pad.game.gameStatus === "MINIGAME_POST_MENU" && pad.game.read("game.pauseControl.state") === 3, { limit: 400, off: 20, what: "the menu after the game" });
}

export function scores(pad) {
  return `points ${read(pad, "miniGameCurrentPoints")}, ranks ${read(pad, "playerSlots.rank")}, result ${read(pad, "winLossResult")}, frame ${pad.game.frame}`;
}

// Plays Toy Field until the game is over: pitches, bats and fields at random, but swings when the ball comes.
export function* playToyField(pad, port, random) {
  const { game } = pad, over = () => ["END_OF_GAME", "MVP_END_GAME", "0x24", "MINIGAME_POST_MENU"].includes(game.gameStatus);
  const slot = () => [0, 1, 2, 3].find((i) => read(pad, `playerSlots.characterIndex[${i}]`) === port);
  while (!over()) {
    const batting = game.gameStatus === "AT_BAT" && read(pad, "rosterID") === slot();
    if (batting) {
      const lead = 4 + random.below(8), charge = random.chance(0.4);
      const ball = () => game.gameStatus === "AT_BAT" && game.read("game.g_Pitcher.pitcherActionState") === 3;
      while (game.gameStatus === "AT_BAT" && !ball()) {
        pad.hold(charge ? "A" : "-", { port, stick: [random.below(3) * 40 - 40, 0] });
        yield* pad.wait(4);
      }
      while (ball() && game.read("game.g_Pitcher.framesUntilBallReachesBatterZ") > lead) yield;
      pad.hold(charge ? "-" : "A", { port, stick: [random.below(160) - 80, random.below(160) - 80] });
      yield* pad.wait(20);
      pad.hold("-", { port });
      yield* pad.wait(10);
    } else {
      const status = game.gameStatus, until = game.poll + 30 + random.below(60);
      yield* playRandomly(pad, port, random, () => over() || game.poll > until || game.gameStatus !== status, { idle: 0.3 });
      yield;
    }
  }
  pad.hold("-", { port });
}

export function* toyFieldResults(pad) {
  yield* pad.tapUntil("A", () => pad.game.gameStatus === "MINIGAME_POST_MENU" && pad.game.read("game.pauseControl.state") === 3, { limit: 600, off: 20, what: "the menu after the game" });
}

// A game of Toy Field from the title screen to the menu after the results. innings: see instructions().
export function* toyField(pad, { seed = 1, players = [0], innings = 0 } = {}) {
  const random = randomNumbers(seed);
  yield* pad.passTitle();
  yield* pad.mainMenu("TOY_FIELD");
  yield* chooseCharacters(pad, random, { players, moves: random.below(6), strength: () => random.below(4) });
  yield* instructions(pad, { pages: random.below(4), innings });
  yield* pad.together(...players.map((port) => playToyField(pad, port, randomNumbers(seed * 10 + port))));
  pad.note(scores(pad));
  yield* toyFieldResults(pad);
}

// Mario Grand Prix after the characters: the six minigames in a row, and the standings, to the menu at the end.
export function* grandPrix(pad, random, { players = [0], play = playRandomly, rounds = 6 } = {}) {
  yield* atStatus(pad, "0x28"); // its own instructions
  yield* pad.tapUntil("A", () => pad.game.gameStatus === "MINIGAME_READY", { off: 40 });
  for (let round = 1; round <= rounds; round++) {
    yield* instructions(pad);
    yield* pad.together(...players.map((port) => play(pad, port, randomNumbers(random.below(1e9)), () => finished(pad))));
    pad.note(`round ${read(pad, "grandPrixRound")}, ${pad.game.minigame}: ${scores(pad)}`);
    yield* results(pad);
    if (round < rounds) yield* pad.tapUntil("A", () => pad.game.gameStatus !== "MINIGAME_POST_MENU", { off: 20 });
  }
}

// A minigame from the title screen to the menu after the results. The seed decides the characters, the opponents and the play.
export function* minigame(pad, name, { seed = 1, players = [0], difficulty = 0, extra = 0, pages = 0, play = playRandomly } = {}) {
  const random = randomNumbers(seed);
  yield* pad.passTitle();
  yield* pad.mainMenu("MINIGAMES");
  yield* chooseMinigame(pad, name);
  yield* chooseCharacters(pad, random, { players, difficulty, extra, moves: random.below(6), strength: () => random.below(4) });
  yield* instructions(pad, { pages });
  yield* playMinigame(pad, players, seed, play);
}

export function* playMinigame(pad, players, seed, play) {
  yield* pad.until(() => !finished(pad), "the minigame"); // it still says so just after "try again"
  yield* pad.together(...players.map((port) => play(pad, port, randomNumbers(seed * 10 + port), () => finished(pad))));
  pad.note(scores(pad));
  yield* results(pad);
}

const pause = (pad, member) => pad.game.read(`game.pauseControl.${member}`);

// Chooses a row of the menu that is open: the one after a game or, with A, the pause menu.
export function* chooseRow(pad, row) {
  for (let i = 0; pause(pad, "cursor") !== row; i++) {
    if (i > 20) throw new Error(`the menu has no row ${row}; ${pad.game.status()}`);
    yield* pad.tap("DOWN", { off: 12 });
  }
  yield* pad.press("A");
}
