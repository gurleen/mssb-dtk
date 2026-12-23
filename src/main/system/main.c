#include "main/system/main.h"
#include "main/graphics/graphic.h"
#include "main/system/scene_task_list.h"
#include "main/ui/spani_default.h"
#include "main/system/system_state.h"
#include "main/file/dvd_cancel.h"
#include "main/graphics/graphic_state.h"
#include "main/movie/movie.h"
#include "Dolphin/pad.h"
#include "main/system/controller.h"
#include "static/menu_control.h"
#include "game/match_setup/game_rel_entry.h"
#include "main/frontend/character_select.h"
#include "main/effects/particle_effects.h"
#include "main/system/progressive_mode.h"
#include "main/system/scene_task_run.h"
#include "main/system/controller_init.h"
#include "main/sound/sound_setup.h"
#include "main/sound/sound.h"
#include "main/file/character_files.h"
#include "main/file/dvd_init.h"
#include "main/text/text.h"
#include "main/graphics/screen_capture.h"
#include "main/graphics/shadow_map.h"
#include "main/system/video_rate.h"
#include "main/frontend/mb_subfunc.h"
#include "main/system/rel_loader.h"
#include "main/file/convert_path.h"
#include "menus/system/menu_screen.h"
#include "main/effects/ball_water.h"
#include "main/graphics/debug_font.h"
#include "main/graphics/sprt.h"
#include "main/model/model.h"
#include "main/team_management/character_tables.h"
#include "main/ui/scene_transition.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/OS/OSError.h"
#include "Dolphin/os.h"
#include "Dolphin/vi.h"
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/rand.h"

/* Holding all three for 30 frames requests a reset. */
#define RESET_COMBO (PAD_BUTTON_START | PAD_BUTTON_X | PAD_BUTTON_B)
#define RESET_COMBO_FRAMES 30

#if VERSION < VERSION_JP // only the demos end after a time
#define TRIAL_ENDED_FRAMES 180
#define TRIAL_IDLE_FRAMES 3600 // one minute without input ends the trial
#endif

// 0x80008E00-0x800096DC: one translation unit by its .sbss (docs/splits.md,
// 2026-11-21): main, the former File_0x80008fd0.c (PostRetraceCallback) and
// the unowned setBlackScreenCallback ... registerBaseSceneTasks, which have no C yet.


SystemState g_System;

/* The two per-frame draw-callback lists (0x40 each), indexed by drawBufferIndex. */
static u8 drawCallbackLists[0x80];

/* .sbss, declared in reverse address order (MWCC emits .sbss last-declared first). */
s32 s32ProgId;
s32 s32DataId;
#if VERSION < VERSION_JP // the demos go back to the title screen after a match, unless this is set
s32 returnToMenuAfterMatch;
#endif
MenuControl* menuControlVariables;
u8 challengeSelectState[8];
u8 resetButtonPressed;
u8 resetComboTriggered;
u8 drawBufferIndex;
#if VERSION >= VERSION_JP // the demos have no active decoder
void* activeDecoder;
#endif
void (*blackScreenCallback)(s32);
#if VERSION >= VERSION_JP // the demos keep three other counters here
u8 resetComboReleasedFrames;
#endif
#if VERSION >= VERSION_US
s32 resetComboHeldFrames;
s32 resetEnabled;
s32 mutedForDiscError;
#elif VERSION >= VERSION_JP
u8 resetComboHeldFrames;
#else
u8 resetComboHeldFrames;
s32 trialEndedState; // counts up from -180 while the message that the trial has ended is shown, then 1
s32 idleFrames;      // since the last input on any controller
#endif
u8 discErrorActive;
s32 discErrorStatus;

/* All-zero clear colour (black) used when shadows are drawn. */
DECL_SECT(".sdata2") const u32 shadowClearColor;

void setBlackScreenCallback(void (*callback)(s32)) {
    blackScreenCallback = callback;
}

// Records whether the drive reports an error, and which one.
static inline void updateDiscErrorStatus(void) {
    switch (*(s8*)&g_DiskLoader.driveStatus) {
    case DVD_STATE_END:
        discErrorActive = 0;
        break;
    case DVD_STATE_FATAL_ERROR:
    case DVD_STATE_NO_DISK:
    case DVD_STATE_COVER_OPEN:
    case DVD_STATE_WRONG_DISK:
    case DVD_STATE_RETRY:
        discErrorStatus = *(s8*)&g_DiskLoader.driveStatus;
        discErrorActive = 1;
        break;
    }
}

#if VERSION >= VERSION_JP
// Counts the reset combo; returns nonzero when main should leave its loop.
static inline s32 resetRequested(u8 cur) {
    u16 held;

    held = g_PadInput[0].hold;
#if VERSION >= VERSION_US
    if (resetEnabled != 0)
#endif
    {
        if ((held & RESET_COMBO) != RESET_COMBO) {
            if (g_System.resetAllowed == 0 || g_System.resetComboReleased == 0) {
                if (resetComboReleasedFrames >= 5) {
                    g_System.resetComboReleased = 1;
                }
            }
            resetComboHeldFrames = 0;
            resetComboReleasedFrames = resetComboReleasedFrames + 1;
        } else {
            if (g_System.resetAllowed != 0 && g_System.resetComboReleased != 0) {
                resetComboReleasedFrames = 0;
                resetComboHeldFrames = resetComboHeldFrames + 1;
            }
        }
#if VERSION >= VERSION_US
        if ((u32)resetComboHeldFrames >= RESET_COMBO_FRAMES) {
#else
        if (resetComboHeldFrames >= RESET_COMBO_FRAMES) {
#endif
            resetComboTriggered = 1;
        }
    }

    if (g_System.consoleMenuRequested != 0) {
        return 1;
    }
    if (resetButtonPressed != 0 || resetComboTriggered != 0) {
        if (OSGetResetButtonState() == 0 && !(cur != 0 && *(s8*)&g_DiskLoader.driveStatus == DVD_STATE_FATAL_ERROR)) {
            if (g_System.resetAllowed != 0) {
                return 1;
            }
        }
    }
    return 0;
}
#else // in the demos a reset, or a minute without input, first shows that the trial has ended
// Returns 1 when main should leave its loop, and a negative number while the message is shown.
static inline s32 resetRequested(u32 cur) {
    u16 held;

    if (trialEndedState < 0) {
        trialEndedState++;
        if (trialEndedState == -1) {
            trialEndedState = 1;
        }
        return trialEndedState;
    }

    held = g_PadInput[0].hold;
    if (g_System.resetAllowed != 0 && g_System.resetComboReleased != 0 && (held & RESET_COMBO) == RESET_COMBO) {
        resetComboHeldFrames++;
    } else {
        resetComboHeldFrames = 0;
    }
    if (resetComboHeldFrames >= RESET_COMBO_FRAMES) {
        resetComboTriggered = 1;
    }

    if (g_System.consoleMenuRequested != 0) {
        return 1;
    }
    if (resetButtonPressed != 0 || resetComboTriggered != 0) {
        if (OSGetResetButtonState() == 0 && !(cur != 0 && *(s8*)&g_DiskLoader.driveStatus == DVD_STATE_FATAL_ERROR)) {
            if (g_System.resetAllowed != 0) {
                trialEndedState = -TRIAL_ENDED_FRAMES;
            }
        }
    }

    if (g_System.resetAllowed == 0 || g_System._24 == 0 ||
        (g_PadInput[0].hold | g_PadInput[1].hold | g_PadInput[2].hold | g_PadInput[3].hold) != 0) {
        idleFrames = 0;
    } else {
        idleFrames++;
    }
    if (idleFrames > TRIAL_IDLE_FRAMES) {
        if (!(cur != 0 && *(s8*)&g_DiskLoader.driveStatus == DVD_STATE_FATAL_ERROR)) {
            if (g_System.resetAllowed != 0 && g_System._24 != 0) {
                trialEndedState = -TRIAL_ENDED_FRAMES;
            }
        }
    }
    return 0;
}
#endif

#if VERSION >= VERSION_US
s32 checkResetRequested(void) {
    updateDiscErrorStatus();
    return resetRequested(discErrorActive);
}
#endif


void PostRetraceCallback(u32 retraceCount) {
#if VERSION >= VERSION_US
    if (OSGetResetButtonState() && resetEnabled != 0) {
#else
    if (OSGetResetButtonState()) {
#endif
        resetButtonPressed = 1;
    }
}

#if VERSION >= VERSION_US
void enableReset(void) {
    resetEnabled = TRUE;
}
#endif

#if VERSION >= VERSION_JP // the demos have no active decoder
void* setActiveDecoder(void* p) {
    void* old = activeDecoder;

    activeDecoder = p;
    return old;
}
#endif

u8 isDiscErrorActive(void) {
    updateDiscErrorStatus();
    return discErrorActive;
}

void uiDrawTask(void) {
    updateAndDrawUIRecords();
}

void modelAnimationTask(void) {
    updateDiscErrorStatus();
    if (discErrorActive != 1) {
        updateModelAnimations();
    }
}

void registerBaseSceneTasks(void) {
    insertSceneTask(modelAnimationTask, 0x6000);
    insertSceneTask(uiDrawTask, 0x7000);
}

// Nothing in the European release, which has already stopped them.
static inline void stopMotors(void) {
#if VERSION <= VERSION_US
    PADControlMotor(0, PAD_MOTOR_STOP_HARD);
    PADControlMotor(1, PAD_MOTOR_STOP_HARD);
    PADControlMotor(2, PAD_MOTOR_STOP_HARD);
    PADControlMotor(3, PAD_MOTOR_STOP_HARD);
#endif
}

void main(void) {
#if VERSION >= VERSION_JP // the demos keep the disc error and the draw token in one variable
    void* sem;
    u32 mode = 0;
    s32 ret;
    u32 status;
    u16 token;
    u8 cur;
#else
    u32 mode;
    s32 ret;
    u32 cur = 0;
#endif
#if VERSION >= VERSION_EU
    u32 code;

    OSReport("start!");
#endif
    initRenderMode(NULL, 0x40000, 0x10);
    initShadowMaps(1);
    initDiscErrorTexture();
    initDebugFontTexture();
    initializeDVDSystem();
#if VERSION >= VERSION_JP // the demos have no read timeout
    setDiskReadTimeout(1, 0x438);
#endif
    StartThreadForReadingFromDisk();
    f_initSound();
    initInputDevices();
    resetAllDrawingStructs_tonop();
    initDrawCallbackList((DrawCallbackNode *)(drawCallbackLists + (drawBufferIndex << 6)), 0x10);
    initMemoryCards();
    DrawShadows(0);
    initUISystem();
    resetUIRecords();
    resetButtonPressed = 0;
    resetComboTriggered = 0;
    VISetPostRetraceCallback(PostRetraceCallback);
#if VERSION >= VERSION_EU
    resetEnabled = TRUE;
    g_System.resetAllowed = 1;
    g_System.resetComboReleased = 1;
#elif VERSION >= VERSION_US
    g_System.resetAllowed = 0;
#else
    g_System.resetAllowed = 1;
#endif
#if VERSION < VERSION_JP // the demos start with the reset after a minute without input switched on
    g_System.resetComboReleased = 1;
    g_System._24 = 1;
#elif VERSION <= VERSION_US
    g_System.resetComboReleased = 0;
#endif
    g_System.consoleMenuRequested = 0;
#if VERSION >= VERSION_US
    g_System.resetCode = OSGetResetCode();
#else
    g_System.restartedByGame = OSGetResetCode() == 1;
#endif
    initParticleSystem();
    initScreenBlur();
    resetEffectState();
    g_System.animationsFrozen = 0;
    resetCharGridTransitions();
#if VERSION >= VERSION_EU
    if (HAS_RESET_CODE(RESET_CODE_VIDEO_RATE_CHOSEN)) {
        initVideoRate(OSGetEuRgb60Mode() == 0);
    } else {
        initVideoRate(1);
    }
    setHealthWarningShown(HAS_RESET_CODE(RESET_CODE_HEALTH_WARNING_SHOWN));
    setVideoRateChosen(HAS_RESET_CODE(RESET_CODE_VIDEO_RATE_CHOSEN));
#endif
    loadDefaultMinigameRecords();

#if VERSION >= VERSION_JP // the demos name the semaphore where they wait for it
    sem = &g_Graphic.doneSemaphore;
#endif


#if VERSION >= VERSION_JP
    do {
#else // the demos look for a reset at the start of the loop, and stop the game while the last message is shown
    while (TRUE) {
        ret = resetRequested(cur);
        if (ret > 0) {
            break;
        }
        mode = ret | cur;
#endif
        if (mode == 0) {
            applyCharacterActorControls();
            drawShadowMap();
        }
        wakeDrawThread(1);
        OSWaitSemaphore(DEMO_VALUE(&g_Graphic.doneSemaphore, sem));
        GXSetCurrentGXThread();
        if (mode == 0) {
            drawScene3D();
        }
        wakeDrawThread(0);
        drawBufferIndex ^= 1;
        readControllers();
        initDrawCallbackList((DrawCallbackNode *)(drawCallbackLists + (drawBufferIndex << 6)), 0x10);

#if VERSION < VERSION_JP // only the demos end after a time
        if (ret < 0) {
            showTrialEndedScreen();
        } else {
#endif
        updateDiscErrorStatus();

        cur = discErrorActive;
#if VERSION >= VERSION_JP // in the demos a disc error doesn't mute the sound or pause a movie here
        if (mode != cur) {
#if VERSION >= VERSION_US
            if (cur == 0) {
                // Cast: checkResetRequested returns s32 with no arguments; restoreMasterVolume takes a void(void) callback.
                ret = restoreMasterVolume((void (*)(void))checkResetRequested);
                mutedForDiscError = 0;
            } else {
                // Cast: checkResetRequested returns s32 with no arguments; muteMasterVolume takes a void(void) callback.
                ret = muteMasterVolume((void (*)(void))checkResetRequested);
                mutedForDiscError = 1;
            }
            if (ret != 0) {
                break;
            }
#else
            if (cur == 0) {
                sndMasterVolume(0x7F, 1, 1, 1);
            } else {
                sndMasterVolume(0, 1, 1, 1);
            }
#endif
        }
        mode = cur;

        if (activeDecoder != NULL) {
            status = movie_getStatus(activeDecoder);
            if ((s32)cur != 0 && (status == MOVIE_PLAYING || (status & MOVIE_STATUS_DRIVE_ERROR) != 0)) {
                movie_pause(activeDecoder);
            } else if ((s32)cur == 0 && movie_getStatus(activeDecoder) == MOVIE_PAUSED) {
                movie_play(activeDecoder, ((MovieDecoder *)activeDecoder)->mode);
            }
        }
#endif

        if (cur != 0) {
            setDiscErrorScreen(discErrorStatus);
        } else {
            runSceneTasks();
            flushSpriteLayers();
        }
#if VERSION < VERSION_JP // only the demos end after a time
        }
#endif

        OSWaitSemaphore(DEMO_VALUE(&g_Graphic.doneSemaphore, sem));
        GXSetCurrentGXThread();
        captureBlurFrame();
        while (*(volatile u8 *)&g_Graphic.drawing != 0) {
        }
        GXSetCurrentGXThread();
        GXFlush();
        if (GetDrawShadows() != 0) {
            GXColor clear = *(GXColor *)&shadowClearColor;
            GXSetCopyClear(clear, 0x00FFFFFF);
        }

        waitRetraceAndCopyDisp();
        if (blackScreenCallback != NULL) {
            VISetBlack(TRUE);
            VIFlush();
            VIWaitForRetrace();
#if VERSION >= VERSION_EU
            blackScreenCallback(videoIs50Hz != 1);
#else
            blackScreenCallback(getProgressiveMode());
#endif
            VISetBlack(FALSE);
            VIFlush();
            VIWaitForRetrace();
        }

        blackScreenCallback = NULL;
#if VERSION >= VERSION_JP // the demos look for a reset at the start of the loop
    } while (!resetRequested(cur));
#else
    }
#endif

#if VERSION >= VERSION_EU
    PADControlAllMotors(motorsOff);
    OSReport(motorsOffMessage);
#endif
#if VERSION >= VERSION_US
    DVDDumpWaitingQueue();
#endif
    GXSetCurrentGXThread();
#if VERSION >= VERSION_JP // the demos reuse cur for the token
    token = (u16)rand();
    GXSetDrawSync(token);
    GXFlush();
    while (GXReadDrawSync() != token) {
    }
#else
    cur = (u16)rand();
    GXSetDrawSync(cur);
    GXFlush();
    while (GXReadDrawSync() != cur) {
    }
#endif
#if VERSION >= VERSION_US
    AIRegisterStreamCallback(0);
    AIResetStreamSampleCount();
    AISetStreamPlayState(0);
#endif
    soundQuit();
    VISetBlack(TRUE);
    VIFlush();
    VIWaitForRetrace();
    recalibrateControllers();

    if (g_System.consoleMenuRequested != 0) {
#if VERSION <= VERSION_JP
        OSReport(gotoIplMessage);
#endif
        stopMotors();
        OSResetSystem(DEMO_VALUE(0, 1), 0, 1);
    } else {
#if VERSION >= VERSION_US
        mode = 0;
        if (DVDCheckDisk() != 0 && mutedForDiscError == 0
#if VERSION >= VERSION_EU
            && DVDGetDriveStatus() != DVD_STATE_WAITING
#endif
        ) {
            mode = 1;
        }
        mode = (mode == 0);
#else
        OSReport(restartMessage);
#endif
        stopMotors();
#if VERSION >= VERSION_EU
        if (!mode) {
            code = (videoIs50Hz != 1 ? RESET_CODE_60HZ : 0) | 1 | (isHealthWarningShown() ? RESET_CODE_HEALTH_WARNING_SHOWN : 0) |
                   (isVideoRateChosen() ? RESET_CODE_VIDEO_RATE_CHOSEN : 0);
        } else {
            code = 1;
        }
        OSResetSystem(mode, code, 0);
#elif VERSION >= VERSION_US
        OSResetSystem(mode, (getProgressiveMode() ? 2 : 0) | 1, 0);
#else
        if (resetComboTriggered) {
            OSResetSystem(0, 1, 0);
        } else {
            OSResetSystem(0, DEMO_VALUE(0, 1), 0);
        }
#endif
    }
}

#if VERSION < VERSION_JP // the pause menu and the minigame menus of the demos call it when the player quits
void setReturnToMenuAfterMatch(int value) {
    returnToMenuAfterMatch = value;
}
#endif

const char aaaaDatPath[] = "aaaa.dat";
const char zzzzDatPath[] = "ZZZZ.dat";

void PrepFilesToBeLoaded(void) {
    RelLoaderNode* node;

    node = (RelLoaderNode*)currentDrawingItem;
    g_System.heapLo = (u32)g_Graphic.stackStart;
    g_System.heapHi = (u32)g_Graphic.stackEnd;
    s32ProgId = ConvertPathToEntryNum(&aaaaDatFileDescriptor.path);
    s32DataId = ConvertPathToEntryNum(&zzzzDatFileDescriptor.path);
    node->loaderState = REL_LOADER_START;
    currentDrawingItem->func = handleLoadingProcess;
    OSReport("s32ProgId=%d\n", s32ProgId);
    OSReport("s32DataId=%d\n", s32DataId);
    g_PadSettings.repeatRate = 4;
    g_System.menuEntry = MENU_ENTRY_AFTER_MATCH;
}
