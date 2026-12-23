/* Hooks around the game: the host learns of each simulated frame and of progress, and the opening is skipped. */
#include "platform.h"
#include "Dolphin/os.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "main/system/main.h"
#include "main/file/hand_item_queue.h"
#include "main/system/system_state.h"
#include "main/system/scene_task_list.h"
#include "main/system/rel_loader.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/stadium_draw.h"

void gameSimulate1Frame(void);
extern s32 attractPlaysDemoNext; /* boot_scenes.c */

/* The build script gives the game's own function the name above. */
__attribute__((noinline)) void simulate1FrameOfTheGame(void) {
    gameSimulate1Frame();
    hostSimulated();
}

/* Goes to the title screen instead of the health warning, the logos and the movie. The loader sets the entry once,
 * before it loads the menus, and the menus read it when they start. The skipped screens also load the character pack
 * to ARAM, one step of the queue per frame, and the title waits for it. After a demo match the title would play the
 * movie, which needs its decoding threads. Here it always starts a match. */
void platformSkipOpening(void) {
    if (g_System.bootEntry == BOOT_ENTRY_COLD) {
        g_System.bootEntry = BOOT_ENTRY_TITLE;
    }
    if (g_FileLoader.aramCachePending && g_DiskLoader.entryNum == s32DataId) {
        updateFileLoadQueue();
    }
    attractPlaysDemoNext = 1;
}

/* Reports the state of the loader and the score, each time one of them changes. */
void platformReportProgress(u32 retrace) {
    static struct Progress {
        u8 loader, menuEntry, loadStep, demoState;
        u8 inning, half, runs[2];
    } last = {0xFF};
    BOOL playing = ((RelLoaderNode*)&relLoaderNode)->loaderState == REL_LOADER_RUN_GAME;
    struct Progress now = {
        .loader = ((RelLoaderNode*)&relLoaderNode)->loaderState,
        .menuEntry = g_System.menuEntry,
        .demoState = g_System.demoState,
        .loadStep = playing ? g_SimulationControl.loadStep : 0,
        .inning = playing ? g_Scores.Inning : 0,
        .half = playing ? g_Scores.halfInning : 0,
    };

    if (playing) {
        now.runs[0] = g_Scores.scores[0].total;
        now.runs[1] = g_Scores.scores[1].total;
    }
    if (__builtin_memcmp(&now, &last, sizeof(now)) != 0) {
        last = now;
        OSReport("[retrace %d] loader state %d, menu entry %d, load step %d, demo state %d, frame %d, inning %d.%d, score %d-%d\n", retrace,
                 now.loader, now.menuEntry, now.loadStep, now.demoState, playing ? FrameCountOfEntireGame.frameCount : 0, now.inning, now.half,
                 now.runs[0], now.runs[1]);
    }
}
