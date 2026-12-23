/* Sound: MusyX and the audio interface, silent. Every effect and song counts as ended at once. */
#include "platform.h"
#include "Dolphin/ai.h"
#include "musyx/musyx.h"

s32 sndInit(u8 voices, u8 music, u8 sfx, u8 studios, u32 flags, u32 aramSize) { return 0; }
void sndQuit(void) { }
void sndSetHooks(SND_HOOKS* hooks) { }
u32 sndPushGroup(void* project, u16 group, void* samples, void* directory, void* pool) { return TRUE; }
bool32 sndPopGroup(void) { return TRUE; }
void sndOutputMode(SND_OUTPUTMODE mode) { }
void sndVolume(u8 volume, u16 time, u8 group) { }
void sndMasterVolume(u8 volume, u16 time, u8 music, u8 fx) { }
void sndSilence() { }

SND_VOICEID sndFXStartEx(SND_FXID id, u8 volume, u8 pan, u8 studio) { return SND_ID_ERROR; }
SND_VOICEID sndFXCheck(SND_VOICEID voice) { return SND_ID_ERROR; }
bool32 sndFXCtrl(SND_VOICEID voice, u8 control, u8 value) { return FALSE; }
bool32 sndFXCtrl14(SND_VOICEID voice, u8 control, u16 value) { return FALSE; }
bool32 sndFXKeyOff(SND_VOICEID voice) { return FALSE; }

u32 sndSeqPlayEx(u16 group, u16 song, void* data, SND_PLAYPARA* parameters, u8 studio) { return SND_ID_ERROR; }
void sndSeqStop(s32 sequence) { }
void sndSeqVolume(u8 volume, u16 time, u32 sequence, u8 mode) { }
bool32 sndSeqGetValid(s32 sequence) { return FALSE; }
bool32 sndSeqLoop(s32 sequence, bool32 on) { return FALSE; }

unsigned long sndAddEmitter(SND_EMITTER* emitter, SND_FVECTOR* position, SND_FVECTOR* direction, f32 maxDistance, f32 comp, unsigned long flags,
                            unsigned short id, unsigned char maxVolume, unsigned char minVolume, SND_ROOM* room) { return 0; }
bool32 sndUpdateEmitter(SND_EMITTER* emitter, SND_FVECTOR* position, SND_FVECTOR* direction, u8 maxVolume, SND_ROOM* room) { return FALSE; }
unsigned long sndRemoveEmitter(SND_EMITTER* emitter) { return 0; }
bool32 sndCheckEmitter(SND_EMITTER* emitter) { return FALSE; }
unsigned long sndAddListener(SND_LISTENER* listener, SND_FVECTOR* position, SND_FVECTOR* direction, SND_FVECTOR* heading, SND_FVECTOR* up,
                             f32 front, f32 back, f32 speed, unsigned long flags, unsigned char volume, SND_ROOM* room) { return 0; }
unsigned long sndUpdateListener(SND_LISTENER* listener, SND_FVECTOR* position, SND_FVECTOR* direction, SND_FVECTOR* heading, SND_FVECTOR* up,
                                u8 volume, SND_ROOM* room) { return 0; }
unsigned long sndRemoveListener(SND_LISTENER* listener) { return 0; }

void sndSetAuxProcessingCallbacks(u8 studio, SND_AUX_CALLBACK a, void* userA, u8 midiA, SND_SEQID sequenceA, SND_AUX_CALLBACK b, void* userB,
                                  u8 midiB, SND_SEQID sequenceB) { }
void sndAuxCallbackReverbHI(u8 reason, SND_AUX_INFO* info, void* user) { }
bool32 sndAuxCallbackPrepareReverbHI(SND_AUX_REVERBHI* reverb) { return TRUE; }
void sndAuxCallbackChorus(u8 reason, SND_AUX_INFO* info, void* user) { }
bool32 sndAuxCallbackPrepareChorus(SND_AUX_CHORUS* chorus) { return TRUE; }

void AIInit(u8* stack) { }
void AIInitDMA(u32 address, u32 length) { }
u32 AIGetDMAStartAddr(void) { return 0; }
u32 AIGetDSPSampleRate(void) { return 0; }
AIDCallback AIRegisterDMACallback(AIDCallback callback) { return NULL; }
AISCallback AIRegisterStreamCallback(AISCallback callback) { return NULL; }
void AIResetStreamSampleCount(void) { }
void AISetStreamPlayState(u32 state) { }
void AISetStreamTrigger(u32 trigger) { }
void AISetStreamVolLeft(u8 volume) { }
void AISetStreamVolRight(u8 volume) { }
