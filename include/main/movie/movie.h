#ifndef __MOVIE_MOVIE_H_
#define __MOVIE_MOVIE_H_

#include "mssbTypes.h"
#include "Dolphin/OS/OSMessage.h"
#include "Dolphin/OS/OSThread.h"
#include "Dolphin/OS/OSUtil.h"
#include "Dolphin/ai.h"
#include "Dolphin/ar.h"
#include "Dolphin/OS/OSCache.h"
#include "Dolphin/gx.h"
#include "Dolphin/mtx.h"
#include "stl/mem.h"
#include "main/file/aram_stack.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "main/graphics/graphic_state.h"
#include "main/system/memory_stack.h"
#include "HVQM4/hvqm4dec.h"

struct DrawCallbackNode;

/* MovieRing.busy while an ARAM request is in flight. 3 is set when the request is refused. */
typedef enum _MOVIE_RING_BUSY {
    MOVIE_RING_IDLE = 0,
    MOVIE_RING_WRITING = 1, // aramWriteMovieData posted a write
    MOVIE_RING_READING = 2, // aramReadMovieData posted a read
    MOVIE_RING_REFUSED = 3, // the ring could not take the request, so nothing was posted
} MOVIE_RING_BUSY;

typedef struct MovieRing {
    /* 0x00 */ u32 start;
    /* 0x04 */ u32 end;
    /* 0x08 */ u32 readPos;
    /* 0x0C */ u32 writePos;
    /* 0x10 */ u32 size;
    /* 0x14 */ u32 filled;
    /* 0x18 */ volatile u32 writeStep;
    /* 0x1C */ volatile u32 totalWritten;
    /* 0x20 */ volatile u32 totalRead;
    /* 0x24 */ volatile u32 readStep;
    /* 0x28 */ u8 ready;
    /* 0x29 */ volatile u8 busy;
} MovieRing;

typedef struct MovieBuffer {
    /* 0x00 */ u8* streamStart;
    /* 0x04 */ u32 streamSize;
    /* 0x08 */ void* block;
    /* 0x0C */ u32 end;
    /* 0x10 */ u32 pos;
    /* 0x14 */ u32 write;
    /* 0x18 */ u32 size;
    /* 0x1C */ u32 available;
    /* 0x20 */ u32 consumed;
} MovieBuffer;

typedef enum _MOVIE_FLAG {
    MOVIE_PLAYING = 1 << 0,
    MOVIE_PAUSED = 1 << 1,
    MOVIE_STOPPED = 1 << 2,
    MOVIE_BUFFERING = 1 << 3,       // set at the start until every slot holds a frame
    MOVIE_PAUSED_BY_DRIVE = 1 << 4, // the disc cover was opened; resumes by itself
} MOVIE_FLAG;

typedef enum _MOVIE_MODE {
    MOVIE_MODE_AUDIO = 1 << 0, // play the sound, which then drives the clock
    MOVIE_MODE_LOOP = 1 << 1,
} MOVIE_MODE;

/* MovieDecoder.format and movie_open's format argument: the texture format of the decoded frames.
 * movieTexFormats and yuv2rgbConverters are indexed by it. */
typedef enum _MOVIE_FORMAT {
    MOVIE_FORMAT_RGB565 = 0, // 2 bytes a pixel, YUV2RGB_
    MOVIE_FORMAT_RGBA8 = 1,  // 4 bytes a pixel, YUV2RGB
} MOVIE_FORMAT;

/* movie_getStatus returns MOVIE_FLAG bits or one of these. */
#define MOVIE_STATUS_DRIVE_ERROR 0x80000000 // with the drive status in the low bits
#define MOVIE_STATUS_FATAL_ERROR 0xA0000000
#define MOVIE_STATUS_NO_MOVIE    0xC0000000

/* Messages to movie_controlThread. */
typedef enum _MOVIE_MSG {
    MOVIE_MSG_OPEN = 0,
    MOVIE_MSG_PLAY = 1,
    MOVIE_MSG_STOP = 2,
    MOVIE_MSG_CLOSE = 3,
    MOVIE_MSG_QUIT = 4,
} MOVIE_MSG;

typedef enum _MOVIE_PACKET {
    MOVIE_PACKET_AUDIO = 0,
    MOVIE_PACKET_VIDEO = 1,
} MOVIE_PACKET;

typedef enum _MOVIE_FRAME_TYPE {
    MOVIE_FRAME_I = 0x10,
    MOVIE_FRAME_P = 0x20, // from the previous reference frame
    MOVIE_FRAME_B = 0x30, // from both reference frames
} MOVIE_FRAME_TYPE;

/* Results of movie_decodeFrame. */
typedef enum _MOVIE_FRAME_RESULT {
    MOVIE_FRAME_DONE = 0,
    MOVIE_FRAME_BAD_TYPE = 1,
    MOVIE_FRAME_NO_SLOT = 2, // every slot still waits to be shown; try again
    MOVIE_FRAME_SKIPPED = 3, // too late, or a reference frame is missing
} MOVIE_FRAME_RESULT;

/* Results of movie_decodePacket. */
typedef enum _MOVIE_DECODE {
    MOVIE_DECODE_OK = 0,
    MOVIE_DECODE_WAIT = 1, // not enough data read yet
    MOVIE_DECODE_FAILED = 2,
    MOVIE_DECODE_DONE = 3, // past the last block
} MOVIE_DECODE;

typedef enum _MOVIE_SLOT {
    MOVIE_SLOT_EMPTY = 0,
    MOVIE_SLOT_READY = 1,
    MOVIE_SLOT_SHOWN = 2,
} MOVIE_SLOT;

/* A decoded frame. */
typedef struct MovieSlot {
    u8* data;
    u32 frame;
    u8 state; // MOVIE_SLOT
    u8 unk09[3];
} MovieSlot;

typedef struct MovieDecoder {
    char signature[0x10];
    u8 pad010[8];
    u32 blockCount;
    u32 frameCount;
    u8 pad020[0x4];
    u32 frameInterval;
    u32 videoCapacity;
    u8 pad02C[0x4];
    u32 audioCapacity;
    u8 videoHeader[8];
    u8 channels;
    u8 pad03D[3];
    u32 sampleRate;
    u8 pad044[0x1C];
    struct {
        u32 unk00;
        u32 unk04;
        u32 videoPackets;
        u32 audioPackets;
        u32 unk10;
    } blockHeader;
    u8 pad074[0xC];
    struct {
        u16 type;   // MOVIE_PACKET
        u16 format; // MOVIE_FRAME_TYPE for video, the ADPCM format for audio
        u32 size;
    } packet;
    u8 pad088[0x18];
    /* 0x0A0 */ HVQM4Seq video;
    u8 pad0AC[0x14];
    /* 0x0C0 */ HVQM4AudioState audio[2];
    AssetLoadInstructions* source;
    /* 0x0F4 */ MovieSlot planes[6];
    /* 0x13C */ MovieSlot* planePtrs[6];
    /* 0x154 */ u8* audioStart;
    u8* audioRead;
    u8* audioEnd;
    u8* audioWrite;
    /* 0x164 */ u8* videoData;
    u8* audioData;
    u8* textures[2];
    u32 textureIndex;
    /* 0x178 */ u32 blockIndex;
    u32 framePosition;
    u32 currentFrame;
    u32 timedFrames;
    u32 decodeMicros;
    u32 videoPackets;
    u32 audioPackets;
    u8 pad194[0x4];
    /* 0x198 */ OSTime clockStart; // start of the movie, or the last audio mix if the audio drives the clock
    OSTime pauseTime; // when the movie was paused
    /* 0x1A8 */ u64 audioPosition; // audio bytes mixed so far (2 x s16 per sample)
    /* 0x1B0 */ u16 width;
    u16 height;
    s16 top;
    s16 left;
    /* 0x1B8 */ u8 format;
    u8 mode;      // MOVIE_MODE
    u8 flags;     // MOVIE_FLAG
    u8 audioMode; // the AI sample rate, 0xFF without audio
    u8 decoding;
} MovieDecoder;

extern MovieRing movieAramRing;
extern MovieBuffer movieRamBuffer;

extern u8 movieQuitRequested;
extern u8 movieOpened;
extern u8 movieDecodeThreadRunning;
extern u8 movieInitialized;
extern u8 movieUseAram;
extern u8 movieAramWriteCount;
extern u8 movieQuadIndex;
extern DrawCallbackNode movieDrawCallbacks[2];

typedef struct MovieColorTable {
    s16 y[256];
    s16 redV[256];
    s16 greenV[256];
    s16 greenU[256];
    s16 blueU[256];
    u8 clamp[0x600];
} MovieColorTable;

extern MovieColorTable yuvToRgbTable;
typedef void (*MovieConverter)(u8* y, u32* dst, s32 width, s32 height);
extern MovieConverter yuv2rgbConverters[2];
extern u32 movieDrawCallbackIndex;
extern s32 movieAudioDmaIndex;
extern u8 movieAudioVolume;
extern u8 movieAudioDmaBuffers[2][0xF00];
extern u16 movieVolumeCurve[0x80];
extern u32 movieReadPos;
extern u8 movieHasFrame;
extern u8** movieReadPtrs[2];
extern u8** movieWritePtrs[2];
extern u32* movieAvailablePtrs[2];
extern GXTexObj movieTexObj;
extern s16* movieQuadVerts[2];
extern GXTexFmt movieTexFormats[2];
extern f32 movieQuadZ;
extern u8 movieQuadDisplayList[];
extern Mtx44 movieProjectionMtx;
extern u32 movieFileSize;
extern u32 movieStreamFileSize;
extern s32 movieDecodeResult;
extern MovieDecoder* currentMovie;
extern u16 movieAudioDmaSamples;
extern u16 movieAudioDmaBytes;
extern u8 movieDecodeStep;
extern void (*movieFrameCallback)(u32 frame);
extern u8* movieStreamBuf;
extern u32 movieStreamBufSize;
extern AIDCallback moviePrevDmaCallback;
extern s16 movieQuadVerts1[12];
extern ARQRequest movieAramReadRequests[2];
extern ARQRequest movieAramWriteRequests[2];
extern OSMessageQueue movieMessageQueue;
extern OSThread movieDecodeThreadObj;

void consumeDiskStream(s32 consumed);
void startDiskStream(AssetLoadInstructions* instr, u8* buf, s32 size);
void ARQSetChunkSize(u32 size);
void ARQFlushQueue(void);
void cancelDiskStream(void);

void movie_update(void);
u32 movie_getStatus(MovieDecoder* movie);
void movie_setWorkBuffer(MovieDecoder* movie, u8* work);
u32 movie_getWorkSize(MovieDecoder* movie);
BOOL movie_isStopped(MovieDecoder* movie);
void movie_stop(MovieDecoder* movie);
void movie_pause(MovieDecoder* movie);
void movie_play(MovieDecoder* movie, u8 mode);
void movie_close(MovieDecoder* movie);
BOOL movie_isOpen(void);
BOOL movie_open(AssetLoadInstructions* source, MovieDecoder* movie, u8 format, u8 useAram);
void movie_quit(void);
void movie_init(u8* buffer, u32 size);
void movie_draw(struct DrawCallbackNode* node);
void YUV2RGB(u8* y, u32* dst, s32 width, s32 height);
void YUV2RGB_(u8* y, u32* dst, s32 width, s32 height);
void movie_audioDMACallback(void);
void* movie_controlThread(void* argument);
BOOL MovStreamThread(MovieDecoder* movie);
BOOL movie_lastDecodeOk(void);
void* MovDecodeThread(void* arg);
s32 movie_decodePacket(MovieDecoder* movie);
s32 movie_decodeFrame(MovieDecoder* movie, s32 frameType, u32 frameOffset);
BOOL movie_read(void* destination, u32 bytes);

void freeMovieStreamAram(void);
void primeMovieBuffer(void);
BOOL preloadMovieAram(void);
BOOL isMovieStreamReady(void);
void consumeMovieBuffer(u32 n);
BOOL refillMovieRamBuffer(u32 size);
BOOL copyMovieStreamToAram(u32 size);
void aramReadMovieData(u8* dest, u32 size);
void advanceMovieAramRead(u32 request);
void aramWriteMovieData(u8* src, u32 size);
void advanceMovieAramWrite(u32 request);
void initMovieStream(s32 aramSize, u32 size);

#endif // !__MOVIE_MOVIE_H_
