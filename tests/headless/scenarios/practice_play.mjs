// Helpers for the drivers of Practice. Not a scenario.

import { playRandomly, randomNumbers } from "./minigame_play.mjs";

const TYPES = ["PITCHING", "BATTING", "FIELDING", "BASERUNNING", "FREEPLAY"]; // PRACTICE_TYPE, and the order in the menu
const TYPE_SELECT = 0, CHARACTER_SELECT = 6; // PRACTICE_MENU_SCREEN
const PRACTICE_MENU = 10; // SECONDARY_GAME_MODE
const LESSON = 3; // TUTORIAL_STATE
const read = (pad, member) => pad.game.read(`game.g_Practice.${member}`);
const pause = (pad, member) => pad.game.read(`game.pauseControl.${member}`);
const menuOpen = (pad, screen, state) => pad.game.loaded("game") && pad.game.read("game.g_GameLogic.secondaryGameMode") === PRACTICE_MENU && read(pad, "practiceMenuScreen") === screen && read(pad, "practiceState") === state;
export const playing = (pad) => read(pad, "tutorialState") === LESSON;
export const complete = (pad) => read(pad, "completionMenuActive") !== 0;

// From the practice menu to a lesson (0 to 3), or to a kind of free play (0 batting, 1 pitching, 2 batting and running, 3 fielding).
export function* choosePractice(pad, random, type, lesson, { moves = 3 } = {}) {
  const wanted = TYPES.indexOf(type), { game } = pad;
  yield* pad.until(() => menuOpen(pad, TYPE_SELECT, 4), "the practice menu", 2000);
  while (read(pad, "practiceTypeCursor") !== wanted) yield* pad.tap(read(pad, "practiceTypeCursor") < wanted ? "RIGHT" : "LEFT", { off: 24 });
  yield* pad.tapUntil("A", () => read(pad, "practiceMenuScreen") === wanted + 1 || read(pad, "practiceState") > 4, { off: 14 });
  yield* pad.until(() => menuOpen(pad, wanted + 1, 2), "the lessons", 1000);
  while (read(pad, "subMenuCursor") !== lesson) yield* pad.tap(random.chance(0.8) ? "DOWN" : "UP");
  yield* pad.tap("A");
  if (type === "FREEPLAY") {
    yield* pad.until(() => menuOpen(pad, CHARACTER_SELECT, 2), "the characters", 1000);
    yield* pad.wait(30);
    for (let i = 0; menuOpen(pad, CHARACTER_SELECT, 2); i++) {
      if (i > 100) throw new Error(`the driver does not get past the characters; ${game.status()}`);
      for (let j = i ? 1 : moves; j > 0; j--) yield* pad.tap(random.pick(["LEFT", "RIGHT", "UP", "DOWN", "X"]), { off: 6 });
      yield* pad.tap("A", { off: 24 });
    }
  }
  yield* pad.until(() => read(pad, "tutorialState") !== 0, "the lesson to load", 3000);
}

// Reads what Lakitu says and watches him, until the player may try.
export function* watch(pad, { skipAfter = Infinity } = {}) {
  for (let polls = 0; !playing(pad); polls++) {
    if (polls > 20000) throw new Error(`the demonstration does not end; ${pad.game.status()}`);
    const next = read(pad, "instructionComplete_readyToAdvance") || read(pad, "allInstructionsComplete");
    pad.hold(polls % 24 < 2 ? (polls > skipAfter ? "START" : next || read(pad, "currentMessageDoneTyping") ? "A" : "-") : "-");
    yield;
  }
  pad.hold("-");
}

const pitcher = (pad, member) => pad.game.read(`game.g_Pitcher.${member}`);

// What succeeds in each lesson, now and then something else. Each plays once: a pitch, a swing, a play in the field.
const TRIES = {
  *PITCHING(pad, random, lesson) {
    const kind = random.chance(0.15) ? random.below(4) : lesson;
    pad.hold("-", { stick: [random.below(3) * 60 - 60, 0] });
    yield* pad.wait(10 + random.below(20));
    pad.hold(["A", "A", "A+DOWN", "A+R"][kind], { r: kind === 3 ? 200 : 0 });
    yield* pad.wait(kind === 1 ? 50 + random.below(30) : 3);
    for (let i = 0; i < 6; i++) {
      pad.hold("-", { stick: [random.below(200) - 100, 0] });
      yield* pad.wait(5 + random.below(10));
    }
  },
  *BATTING(pad, random, lesson) {
    const { game } = pad, kind = random.chance(0.15) ? random.below(4) : lesson;
    const lead = 3 + random.below(4), star = kind === 3, live = () => game.gameStatus === "AT_BAT";
    if (kind === 2) {
      pad.hold("B");
      yield* pad.wait(60 + random.below(80));
      return;
    }
    const thrown = () => game.read("game.g_Ball.pitchHangtimeCounter"), late = 4 + random.below(5);
    const near = () => thrown() > 0 && (kind === 1 ? thrown() >= pitcher(pad, "frameWhenUnhittable") - late : pitcher(pad, "framesUntilBallReachesBatterZ") <= lead);
    if (kind === 1) {
      while (live() && pitcher(pad, "pitcherActionState") < 2) yield;
      pad.hold("A");
    }
    for (let i = 0; i < 400 && live() && !near(); i++) yield;
    pad.hold(kind === 1 ? "-" : star ? "A+R" : "A", { r: star ? 200 : 0, stick: random.chance(0.4) ? [random.below(160) - 80, random.below(160) - 80] : [0, 0] });
    yield* pad.wait(5);
  },
  *FIELDING(pad, random, lesson) {
    const { game } = pad, holder = () => game.read("game.g_Ball.ballState") === 1 ? 1 : -1;
    for (let i = 0; i < 600 && game.gameStatus === "LIVE_BALL"; i += 2) {
      const who = game.read("game.g_FieldingLogic.selectedFielder");
      if (holder() >= 0) {
        yield* pad.wait(random.below(6));
        yield* pad.press(random.pick(lesson === 1 ? ["A+RIGHT"] : ["A+RIGHT", "A+UP", "A+LEFT", "A+DOWN"]), 3);
        yield* pad.wait(20);
      } else if (who >= 0) {
        const [x, , z] = game.read(`game.g_Fielders[${who}].pos`), [bx, , bz] = game.read("game.g_Ball.ballPosition"), away = Math.hypot(bx - x, bz - z);
        const [tx, tz] = game.read("game.g_Ball.framesSinceBallHitGroundOrWasCaught") > 0 ? [bx, bz] : game.read("game.g_Ball.landingSpotLocation");
        const far = Math.hypot(tx - x, tz - z) || 1, stick = [Math.round((tx - x) / far * 100), Math.round((tz - z) / far * 100)];
        const dive = lesson === 3 && away < 6 && random.chance(0.3);
        pad.hold(dive ? "A" : i % 4 && lesson !== 0 ? "B" : "-", { stick });
        yield* pad.wait(2);
      } else yield* pad.wait(2);
    }
  },
  *BASERUNNING(pad, random, lesson) {
    const way = random.pick(lesson >= 2 ? ["Y", "Y", "Y+RIGHT", "Y+UP", "Y+LEFT", "X"] : ["Y", "Y", "Y", "X"]);
    yield* pad.press(way, 2);
    for (let i = random.below(30); i > 0; i--) {
      yield* pad.press("B", 1);
      yield;
    }
  },
};

// Tries until the lesson's goal is reached and the menu after it is open.
export function* practise(pad, random, type, lesson, { limit = 20000 } = {}) {
  const end = pad.game.poll + limit;
  while (!complete(pad)) {
    if (pad.game.poll > end) throw new Error(`the goal of ${type} ${lesson} is not reached, only ${read(pad, "goalProgress")}; ${pad.game.status()}`);
    const wait = read(pad, "goalReachedInd") || pad.game.gameStatus !== "AT_BAT" && pad.game.gameStatus !== "LIVE_BALL" || type === "FIELDING" && pad.game.gameStatus !== "LIVE_BALL";
    if (wait || read(pad, "guidedMessageActive")) {
      pad.hold(read(pad, "guidedMessageActive") && pad.game.poll % 30 < 2 ? "A" : "-");
      yield;
    } else {
      for (const steps = TRIES[type](pad, random, lesson); !read(pad, "goalReachedInd") && !steps.next().done;) yield;
      pad.hold("-");
      yield* pad.wait(5);
    }
  }
  pad.hold("-");
  yield* pad.until(() => pause(pad, "state") === 2, "the menu after the lesson", 600);
}

// Chooses a row of the menu that is open: the pause menu, or the menu after a lesson.
export function* chooseRow(pad, row) {
  yield* pad.until(() => pause(pad, "state") === 2, "the menu", 600);
  while (pause(pad, "cursor") !== row) yield* pad.tap("DOWN");
  yield* pad.tapUntil("A", () => pause(pad, "state") !== 2 || !read(pad, "pauseMenuActive") && !complete(pad), { off: 20 });
}

// Presses Start until the pause menu is open. It does not open during a pitch in free play, or during a fade.
export function* openPause(pad) {
  yield* pad.tapUntil("START", () => read(pad, "pauseMenuActive") !== 0, { off: 80, limit: 40, what: "the pause menu" });
  yield* pad.until(() => pause(pad, "state") === 2, "the pause menu", 200);
}

export function* playFreely(pad, random, type, polls, style) {
  const end = pad.game.poll + polls;
  while (pad.game.poll < end) {
    const { gameStatus } = pad.game;
    if (gameStatus === "AT_BAT" && type && random.chance(0.7)) yield* TRIES[type](pad, random, random.below(4));
    else {
      const until = pad.game.poll + 40;
      yield* playRandomly(pad, 0, random, () => pad.game.poll >= end || pad.game.poll >= until, style);
    }
    yield;
  }
  pad.hold("-");
}

// A lesson from the title screen over its goal to the lessons again.
export function* guided(pad, type, lesson, { seed = 1 } = {}) {
  const random = randomNumbers(seed);
  yield* pad.passTitle();
  yield* pad.mainMenu("PRACTICE");
  yield* choosePractice(pad, random, type, lesson);
  yield* watch(pad);
  yield* practise(pad, random, type, lesson);
  yield* pad.wait(100);
  yield* chooseRow(pad, lesson === 3 ? 1 : 2);
  yield* pad.wait(200);
}

// Free play of one kind for some time, and out over the pause menu.
export function* free(pad, kind, { seed = 1, polls = 2500 } = {}) {
  const random = randomNumbers(seed);
  yield* pad.passTitle();
  yield* pad.mainMenu("PRACTICE");
  yield* choosePractice(pad, random, "FREEPLAY", kind);
  yield* playFreely(pad, random, ["BATTING", "PITCHING", "BATTING", undefined][kind], polls);
  yield* openPause(pad);
  yield* chooseRow(pad, 3);
  yield* pad.wait(200);
}
