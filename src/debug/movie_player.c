#define REP_HEADER_DATA_FN getRepHeaderData_rep7BA0
#include "debug/movie_player.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "main/system/memory_stack.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "stl/mem.h"
#include "main/file/assets.h"
#include "main/movie/movie.h"
#include "main/system/system_state.h"

/* MoviePlayerScene.step in moviePlayer_play */
enum MOVIE_STEP {
    MOVIE_STEP_ALLOC,
    MOVIE_STEP_OPEN,
    MOVIE_STEP_START,
    MOVIE_STEP_PLAY,
    MOVIE_STEP_STOP, // B was pressed; wait for the movie to end
};

#define MOVIE_BUFFER_SIZE 0x400000

typedef struct MoviePlayer {
    /* 0x00 */ u32 bufSize;
    /* 0x04 */ void *buf;
    /* 0x08 */ void *scratch;
    /* 0x0C */ MovieDecoder *decoder;
} MoviePlayer;

typedef struct MoviePlayerScene {
    /* 0x00 */ void (*func)(void);
    /* 0x04 */ struct DrawingSceneStruct *prev;
    /* 0x08 */ struct DrawingSceneStruct *next;
    /* 0x0C */ struct DrawingSceneStruct *parent;
    /* 0x10 */ s16 state;
    /* 0x12 */ u16 priority;
    /* 0x14 */ u8 step;
    /* 0x15 */ u8 index; // entry of movie1FileDescriptorDebug
} MoviePlayerScene;

u32 movie1FileDescriptorDebug[][4] = {
    {ASSET_MOVIE_MOVIE1},
};

MoviePlayer gMoviePlayer;


// .text:0x0002852C size:0x60
void moviePlayer_init(void) {
    MoviePlayerScene *scene = (MoviePlayerScene *)currentDrawingItem;

    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    scene->step = MOVIE_STEP_ALLOC;
    scene->index = 0;
    currentDrawingItem->func = moviePlayer_select;
}

// .text:0x000284A8 size:0x84
void moviePlayer_select(void) {
    E(u16, INPUT_BUTTON) input = g_PadInput[0].rep;
    MoviePlayerScene *scene = (MoviePlayerScene *)currentDrawingItem;

    if (input & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        // BUG: movie1FileDescriptorDebug has one entry, index 1 is past the end
        scene->index ^= 1;
    } else if (input & INPUT_BUTTON_A) {
        scene->step = MOVIE_STEP_ALLOC;
        currentDrawingItem->func = moviePlayer_play;
    } else if (input & INPUT_BUTTON_B) {
        scene->parent->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
    }
}

// .text:0x000282F4 size:0x1B4
void moviePlayer_play(void) {
    MoviePlayer *st = &gMoviePlayer;
    MoviePlayerScene *scene = (MoviePlayerScene *)currentDrawingItem;
    s32 size;

    switch (scene->step) {
    case MOVIE_STEP_ALLOC:
        st->decoder = _OSAllocFromHeap(0x20, sizeof(MovieDecoder));
        memset(st->decoder, 0, sizeof(MovieDecoder));
        st->bufSize = MOVIE_BUFFER_SIZE;
        st->buf = _OSAllocFromHeap(0x20, MOVIE_BUFFER_SIZE);
        movie_init(st->buf, st->bufSize);
        scene->step++;
        break;
    case MOVIE_STEP_OPEN:
        movie_open((AssetLoadInstructions *)movie1FileDescriptorDebug[scene->index], st->decoder, MOVIE_FORMAT_RGBA8, 0);
        scene->step++;
    case MOVIE_STEP_START:
        if (movie_isOpen() != 0) {
            size = movie_getWorkSize(st->decoder);
            st->scratch = _OSAllocFromHeap(0x20, size);
            movie_setWorkBuffer(st->decoder, st->scratch);
            movie_play(st->decoder, MOVIE_MODE_AUDIO);
            scene->step++;
        }
        break;
    case MOVIE_STEP_PLAY:
        if (g_PadInput[0].trg & INPUT_BUTTON_B) {
            movie_stop(st->decoder);
            scene->step++;
        }
    case MOVIE_STEP_STOP:
        if (movie_isStopped(st->decoder) != 0) {
            movie_close(st->decoder);
            movie_quit();
            setMemoryStackLo((void *)g_System.heapLoAfterRel);
            scene->step = MOVIE_STEP_ALLOC;
            currentDrawingItem->func = moviePlayer_select;
        } else {
            movie_update();
        }
        break;
    }
}
