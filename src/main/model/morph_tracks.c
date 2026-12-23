#include "main/model/morph_tracks.h"
#include "main/system/video_rate.h"
#include "Dolphin/OS/OSCache.h"
#include <string.h>
#include "main/system/main.h"

#if VERSION >= VERSION_JP // the demos have this in bindMorphTracksToActor itself
static inline void bindTracks(MorphFile* file, ActorBindActor* actor) {
    u32* ptr;
    int i;
    int type;
    ActorBindTrack* track;
    u32* extraPtr;
    ActorBindNode* nodes;
    u32 subType;
    u32 val;
    u32 extraVal;
    ActorBindExtra* extra;
    ActorBindSkeleton* skel;

    if (file->tracks == NULL) {
        return;
    }

    file->actor = actor;
    extra = actor->data->extra;
    skel = actor->data->skeleton;
    if (extra == NULL) {
        extraVal = 0;
        nodes = NULL;
    } else {
        if ((extraPtr = extra->ptrA) != NULL) {
            extraPtr = &extraPtr[0x30 / 4];
            extraVal = *extraPtr;
        } else if ((extraPtr = extra->ptrB) != NULL) {
            extraPtr = &extraPtr[0x60 / 4];
            extraVal = *extraPtr;
        } else {
            extraPtr = NULL;
            extraVal = 0;
        }
        nodes = extra->nodes;
    }

    track = file->tracks;
    for (i = 0; i < file->numTracks; i++) {
        subType = track->subType;
        type = track->type;
        switch (type) {
        case BIND_TARGET_NODE:
            ptr = &nodes[track->index].value;
            val = *ptr;
            break;
        case BIND_TARGET_A:
            if (subType == 6) {
                ptr = extraPtr;
                val = extraVal;
            } else {
                ptr = &skel->entries[track->index].targets->a->value;
                val = *ptr;
            }
            break;
        case BIND_TARGET_D:
            ptr = &skel->entries[track->index].targets->d->value;
            val = *ptr;
            break;
        case BIND_TARGET_B:
            ptr = &skel->entries[track->index].targets->b->value;
            val = *ptr;
            break;
        /* 4 to 7 index targets->c[type - 4]. */
        case 4:
        case 5:
        case 6:
        case 7:
            ptr = &skel->entries[track->index].targets->c[type - 4].value;
            val = *ptr;
            break;
        }
        track->ptr = ptr;
        track->value = val;
        track++;
    }
}
#endif

#define ACT_DESC(ctl) ((MorphTrack*)((u8*)(ctl) + 0x18 + (ctl)->trackIndex * 8))

s32 morphBias; // added to every blended component; nothing sets it

static inline int ctlMidActive(MorphTrackState* ctl) {
    if (ctl != NULL) {
        return ctl->dirtyBuffers & (1 << (drawBufferIndex != 0));
    }
    return 0;
}

static inline int ctlLowActive(MorphTrackState* ctl) {
    if (ctl != NULL) {
        return ctl->newKeyBuffers & (1 << (drawBufferIndex != 0));
    }
    return 0;
}

u32 getHandTrackFlags(void* p) {
    MorphTrackState* ctl = p;
    MorphTrack* desc = ACT_DESC(ctl);
    s32 i = desc->keyCount;

    while (i-- != 0) {
        if ((f32)desc->keys[i].time <= ctl->time) {
#ifndef LITTLE_ENDIAN_CPU
            return ((u32*)desc->keys)[i] & 0xF0000000;
#else
            const MorphKey* key = &desc->keys[i];
            return (u32)key->hasWeight << 31 | (u32)key->hold << 30 | (u32)key->override << 29 | (u32)key->unk0 << 28;
#endif
        }
    }
    return 0;
}

s32 advanceMorphTrack(void* p) {
    MorphTrackState* ctl = p;
    u32 atRest;
    MorphTrack* desc = ACT_DESC(ctl);
    MorphKey* keys;
    u16 oldIdx;
    s32 done;

    if (ctl->loopsLeft == 0) {
        return 0;
    }
    if (!ctl->active) {
        return 0;
    }
    atRest = 0.0f == ctl->time;
    oldIdx = ctl->keyIndex;
    ctl->time = ctl->time + ctl->speed;
    if (ctl != NULL) {
        ctl->dirtyBuffers = 3;
    }
    done = ctl->time >= (f32)desc->duration;
    if (done) {
        if (ctl->loopsLeft > 0) {
            ctl->loopsLeft--;
        }
        if (ctl->loopsLeft != 0) {
            ctl->time = ctl->time - (f32)desc->duration;
            ctl->keyIndex = desc->keyCount;
            do {
                ctl->keyIndex--;
                keys = desc->keys;
            } while ((f32)keys[ctl->keyIndex].time > ctl->time);
        } else {
            ctl->time = (f32)desc->duration;
        }
    } else if (ctl->keyIndex < desc->keyCount - 1) {
        while (keys = desc->keys, ctl->time >= (f32)keys[ctl->keyIndex + 1].time) {
            ctl->keyIndex++;
        }
    }
    if (atRest != 0 || oldIdx != ctl->keyIndex) {
        if (ctl != NULL) {
            ctl->newKeyBuffers = 3;
        }
    }
    return done;
}

/* The arrays of an actor's model that a morph entry can point into. */
typedef struct MorphSource {
    ActorBindSkeleton* skel;
    u32 extraVal;
    ActorBindNode* nodes;
} MorphSource;

/* A buffer to flush from the data cache. */
typedef struct MorphRange {
    u32 addr;
    u32 size;
} MorphRange;

static inline void getMorphSource(ActorBindActor* actor, MorphSource* src) {
    ActorBindExtra* extra = actor->data->extra;
    u32* extraPtr;

    src->skel = actor->data->skeleton;
    if (extra == NULL) {
        src->extraVal = 0;
        src->nodes = NULL;
    } else {
        if ((extraPtr = extra->ptrA) != NULL) {
            src->extraVal = extraPtr[0x30 / 4];
        } else if ((extraPtr = extra->ptrB) != NULL) {
            src->extraVal = extraPtr[0x60 / 4];
        } else {
            src->extraVal = 0;
        }
        src->nodes = extra->nodes;
    }
}

/* The vertex array that `ent` writes. A kind of 8 or more leaves `range` as it was. */
static inline void getMorphRange(ActMorphEntry* ent, MorphSource* src, MorphRange* range) {
    u32 elemSize = ent->comps * ent->compSize;

    switch (ent->kind) {
    case BIND_TARGET_NODE: {
        ActorBindNode* node = &src->nodes[ent->index];
        range->addr = node->value;
        range->size = elemSize * node->count;
        break;
    }
    case BIND_TARGET_A:
        if (ent->comps == 6) {
            range->addr = src->extraVal;
        } else {
            range->addr = src->skel->entries[ent->index].targets->a->value;
        }
        range->size = elemSize * src->skel->entries[ent->index].targets->a->count;
        break;
    case BIND_TARGET_D: {
        ActorBindArray* d = src->skel->entries[ent->index].targets->d;
        range->addr = d->value;
        range->size = elemSize * d->count;
        break;
    }
    case BIND_TARGET_B: {
        ActorBindArray* b = src->skel->entries[ent->index].targets->b;
        range->addr = b->value;
        range->size = elemSize * b->count;
        break;
    }
    /* 4 to 7 index targets->c[kind - 4]. */
    case 4:
    case 5:
    case 6:
    case 7: {
        ActorBindSubTarget* c = &src->skel->entries[ent->index].targets->c[ent->kind - 4];
        range->addr = c->value;
        range->size = elemSize * c->count;
        break;
    }
    }
}

void applyMorphTrack(void* actorp, void* setp, void* ctlp, s32 slot) {
    ActorBindActor* actor = actorp;
    ActMorphSet* set = setp;
    MorphTrackState* ctl = ctlp;
    MorphTrack* desc = ACT_DESC(ctl);
#if VERSION >= VERSION_JP // the demos write back one address range at the end
    MorphSource src;
    MorphRange range;
#endif
    ActMorphEntry* ent;
    ActMorphRecord* rec;
    u8* srcA;
    u8* srcB;
    u8* dst;
    s32 off;
    s32 g;
    s32 r;
    s32 mode;
    ActMorphGroup* grp;
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
    u32 first;
    u32 rangeStart;
    u32 rangeEnd;
    u32 end;
#endif
    s32 e;
    u8 hold = 0;
    f32 t0;
    f32 t1;
    f32 wi;
    f32 w;
    s32 w24[2];
    s32 w16[2];
    s32 slotA;
    s32 slotB;
    s32 k;
    s32 j;
    s32 start;
    s32 i;
    s32 c;
    s32 n;
    s32 comps;
    s32 elemSize;

    if (set == NULL || set->entries == NULL) {
        return;
    }
    if (!ctlMidActive(ctl) && !ctlLowActive(ctl)) {
        return;
    }

    if (ctl->keyIndex == desc->keyCount || (hold = desc->keys[ctl->keyIndex + 1].hold) != 0) {
        if (!ctlLowActive(ctl)) {
            return;
        }
    }

#if VERSION >= VERSION_JP
    getMorphSource(actor, &src);
#else // the demos show the buffer that the last call wrote, and write the other one
    for (g = 0, ent = set->entries; g < set->entryCount; g++, ent++) {
        *ent->current = ent->buf[ent->select];
        ent->select ^= 1;
    }
#endif

    t0 = (f32)desc->keys[ctl->keyIndex].time;
    if (ctl->keyIndex + 1 == desc->keyCount) {
        t1 = 0.0f;
        hold = 1;
    } else {
        t1 = (f32)desc->keys[ctl->keyIndex + 1].time;
    }

    if (hold) {
        mode = 0;
    } else {
        f32 wA;
        f32 wB;

        if (desc->keys[ctl->keyIndex].hasWeight) {
            wA = 1.0f - (f32)desc->keys[ctl->keyIndex].weight / 100.0f;
        } else {
            wA = 0.0f;
        }
        if (desc->keys[ctl->keyIndex + 1].hasWeight) {
            wB = (f32)desc->keys[ctl->keyIndex + 1].weight / 100.0f;
        } else {
            wB = 1.0f;
        }
        if (ctl->time == t0) {
            w = wA;
            mode = 0;
        } else if (ctl->time == t1) {
            w = wB;
            mode = 1;
        } else {
            f32 ratio = (ctl->time - t0) / (t1 - t0);
            mode = 2;
            w = ratio * (wB - wA) + wA;
        }
        if (1.0f != w && 0.0f != w) {
            mode = 2;
        }
        w24[0] = 16777216.0f * (1.0f - w);
        w24[1] = 0x1000000 - w24[0];
        w16[0] = 65536.0f * (1.0f - w);
        w16[1] = 0x10000 - w16[0];
    }

    if (desc->keys[ctl->keyIndex].override && slot != -1) {
        slotA = slot;
    } else {
        slotA = desc->keys[ctl->keyIndex].slot;
    }
    if (hold) {
        slotB = slotA;
    } else if (desc->keys[ctl->keyIndex + 1].override && slot != -1) {
        slotB = slot;
    } else {
        slotB = desc->keys[ctl->keyIndex + 1].slot;
    }
    wi = 1.0f - w;

#if VERSION < VERSION_JP // for the address range that the demos write back at the end
    rangeStart = 0xFFFFFFFF;
    rangeEnd = 0;
#endif

    for (g = 0; g < set->groupCount; g++) {
        grp = &set->groups[g];
        e = 0;
        rec = grp->records;
        for (r = 0; r < grp->recordCount; r++) {
            if (!ctlMidActive(ctl) || (rec->gated && !ctlLowActive(ctl))) {
                rec = (ActMorphRecord*)((u8*)rec + grp->recordStride);
                continue;
            }
            ent = NULL;
            do {
                if (rec->id == set->entries[e].index && rec->kind == set->entries[e].kind) {
                    ent = &set->entries[e];
                    break;
                }
                e++;
            } while (e < set->entryCount);
            if (ent == NULL) {
                break;
            }
            comps = rec->comps;
            elemSize = rec->elemSize;
            srcA = rec->keyData[slotA];
            srcB = rec->keyData[slotB];
            dst = ent->buf[ent->select];
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
            first = (u32)dst + comps * rec->spans[0].start;
#endif
            off = 0;
            if (rec->gated || hold || mode == 0) {
                for (k = 0; rec->spans[k].count != 0; k++) {
                    start = rec->spans[k].start;
                    n = rec->spans[k].count * (elemSize * comps);
                    memcpy(dst + start * (elemSize * comps), srcA + off, n);
                    off += n;
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
                    end = (u32)&dst[start * (elemSize * comps) + n];
#endif
                }
            } else {
                switch (mode) {
                case 1:
                    for (k = 0; rec->spans[k].count != 0; k++) {
                        start = rec->spans[k].start;
                        n = rec->spans[k].count * (elemSize * comps);
                        memcpy(dst + start * (elemSize * comps), srcB + off, n);
                        off += n;
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
                        end = (u32)&dst[start * (elemSize * comps) + n];
#endif
                    }
                    break;
                case 2:
                    if (rec->kind == MORPH_RECORD_KIND_RGBA4) {
                        /* RGBA4 colours: each 4-bit channel is blended on its own. */
                        for (k = 0; rec->spans[k].count != 0; k++) {
                            start = rec->spans[k].start;
                            for (j = 0; j < rec->spans[k].count; j++) {
                                u16* b = (u16*)(srcB + off);
                                u16* a = (u16*)(srcA + off);
                                ((u16*)dst)[comps * (start + j)] = (s32)((*a & 0xF) * wi + (*b & 0xF) * w) & 0xF;
                                ((u16*)dst)[comps * (start + j)] |= (s32)((*a & 0xF0) * wi + (*b & 0xF0) * w) & 0xF0;
                                ((u16*)dst)[comps * (start + j)] |= (s32)((*a & 0xF00) * wi + (*b & 0xF00) * w) & 0xF00;
                                ((u16*)dst)[comps * (start + j)] |= (s32)((*a & 0xF000) * wi + (*b & 0xF000) * w) & 0xF000;
                                off += elemSize * comps;
                            }
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
                            end = (u32)dst + (start + j) * (elemSize * comps);
#endif
                        }
                    } else if (elemSize == 1) {
                        for (k = 0; rec->spans[k].count != 0; k++) {
                            start = rec->spans[k].start;
                            for (j = 0; j < rec->spans[k].count; j++) {
                                for (i = 0, c = comps; c > 0; c--, i++) {
                                    dst[(start + j) * (comps * elemSize) + i] =
                                        (w24[0] * srcA[off] + w24[1] * srcB[off] + (morphBias << 24)) / 0x1000000;
                                    off += elemSize;
                                }
                            }
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
                            end = (u32)dst + (start + j) * (elemSize * comps);
#endif
                        }
                    } else if (elemSize == 2) {
                        for (k = 0; rec->spans[k].count != 0; k++) {
                            start = rec->spans[k].start;
                            for (j = 0; j < rec->spans[k].count; j++) {
                                s16* b = (s16*)(srcB + off);
                                s16* a = (s16*)(srcA + off);
                                for (i = 0, c = comps; c > 0; c--, i++) {
                                    ((s16*)dst)[comps * (start + j) + i] =
                                        (w16[0] * a[i] + w16[1] * b[i] + (morphBias << 16)) / 0x10000;
                                    off += elemSize;
                                }
                            }
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
                            end = (u32)dst + (start + j) * (comps * elemSize);
#endif
                        }
                    }
                    break;
                }
            }

#if VERSION >= VERSION_JP // the demos write back one address range at the end
            rec = (ActMorphRecord*)((u8*)rec + grp->recordStride);
            getMorphRange(ent, &src, &range);
            DCFlushRangeNoSync((void*)range.addr, range.size);
#else
            if (first < rangeStart) {
                rangeStart = first;
            }
            if (end > rangeEnd) {
                rangeEnd = end;
            }
            rec = (ActMorphRecord*)((u8*)rec + grp->recordStride);
#endif
        }
    }
#if VERSION < VERSION_JP // for the address range that the demos write back at the end
    DCStoreRange((void*)(rangeStart & ~0x1F), ((rangeEnd + 0x1F) & ~0x1F) - (rangeStart & ~0x1F));
#endif

    if (ctl != NULL) {
        ctl->dirtyBuffers = ctl->dirtyBuffers & (1 << (drawBufferIndex == 0));
    }
    if (ctl != NULL) {
        ctl->newKeyBuffers = ctl->newKeyBuffers & (1 << (drawBufferIndex == 0));
    }
}

#if VERSION >= VERSION_JP
void bindMorphTracksToActor(void* file, void* actor) {
    bindTracks(file, actor);
}
#else // the demos do the work here, not in a helper
void bindMorphTracksToActor(void* filep, void* actorp) {
    MorphFile* file = filep;
    u32* ptr;
    int type;
    ActorBindTrack* track;
    u32 extraVal;
    u32* extraPtr;
    u32* data;
    ActorBindActor* actor = actorp;
    u32* source;
    ActorBindNode* nodes;
    ActorBindSkeleton* skel;
    u32 val;
    int i;
    ActorBindExtra* extra;

    if (file->tracks == NULL) {
        return;
    }

    file->actor = actor;
    extra = actor->data->extra;
    skel = actor->data->skeleton;
    if (extra == NULL) {
        extraVal = 0;
        nodes = NULL;
    } else {
        if ((data = extra->ptrA) != NULL) {
            source = &data[0x30 / 4];
            extraVal = *source;
            extraPtr = source;
        } else if ((data = extra->ptrB) != NULL) {
            source = &data[0x60 / 4];
            extraVal = *source;
            extraPtr = source;
        } else {
            extraPtr = NULL;
            extraVal = 0;
        }
        nodes = extra->nodes;
    }

    track = file->tracks;
    for (i = 0; i < file->numTracks; i++) {
        type = track->type;
        switch (type) {
        case BIND_TARGET_NODE:
            source = &nodes[track->index].value;
            val = *source;
            ptr = source;
            break;
        case BIND_TARGET_A:
            if (track->subType == 6) {
                ptr = extraPtr;
                val = extraVal;
            } else {
                source = &skel->entries[track->index].targets->a->value;
                val = *source;
                ptr = source;
            }
            break;
        case BIND_TARGET_D:
            source = &skel->entries[track->index].targets->d->value;
            val = *source;
            ptr = source;
            break;
        case BIND_TARGET_B:
            source = &skel->entries[track->index].targets->b->value;
            val = *source;
            ptr = source;
            break;
        /* 4 to 7 index targets->c[type - 4]. */
        case 4:
        case 5:
        case 6:
        case 7:
            source = &skel->entries[track->index].targets->c[type - 4].value;
            val = *source;
            ptr = source;
            break;
        }
        track->ptr = ptr;
        track->value = val;
        track++;
    }
}
#endif

/* Default track: two keys, at times 0 and 100, both at full weight. */
MorphKey defaultMorphKeys[2] = {
    { 0, 0, 0, 0, 0, 100, 0 },
    { 0, 0, 0, 0, 100, 100, 0 },
};
MorphTrack defaultMorphTrack = { 100, 2, defaultMorphKeys };

static inline void initMorphTrackState(MorphTrackState* ctl) {
    f32 defaultA;
    f32 defaultB;

    if (ctl != NULL) {
        defaultA = 0.0f;
        defaultB = 0.5f;
        ctl->time = defaultA;
        ctl->speed = EU_VALUE(ANIMATION_STEP, defaultB);
        ctl->s08 = 1;
        ctl->trackIndex = 0;
        ctl->keyIndex = 0;
        ctl->loopsLeft = -1;
        ctl->b10 = 1;
        ctl->w14 = 0;
    }
}

void relocateMorphFile(void* file) {
    RelocSub* sub;
    RelocSeq* seq;
    s32 i;
    s32 j;
    RelocFile* f = file;
    s32 k;

    f->_10 = 0;
    if (f->entries != NULL) {
        f->entries = (RelocEntry*)((uptr)file + (uptr)f->entries);
    }
    if (f->seqs != NULL) {
        f->seqs = (RelocSeq*)((uptr)file + (uptr)f->seqs);
    }
    if (f->seqs != NULL) {
        for (i = 0; i < f->seqCount; i++) {
            seq = &f->seqs[i];
            seq->subs = (RelocSub*)((uptr)file + (uptr)seq->subs);
            sub = seq->subs;
            for (j = 0; j < seq->subCount; j++) {
                sub->ptr08 = (void*)((uptr)file + (uptr)sub->ptr08);
                for (k = 0; k < seq->linkCount; k++) {
                    sub->links[k] = (u32)file + sub->links[k];
                }
                sub = (RelocSub*)((u8*)sub + seq->subStride);
            }
        }
    }
    if (f->entries != NULL) {
        for (i = 0; i < f->entryCount; i++) {
            f->entries[i].value0C = (u32)file + f->entries[i].value0C;
        }
    }
}

static inline void selectTrack(MorphTrackState* ctl, MorphEffect* act, s32 id) {
    if ((ctl->active = id > -1)) {
        EffectTrack* track = act->tracks[id];
        ctl->trackIndex = 0;
        ctl->track.duration = track->duration;
        ctl->track.keyCount = track->keyCount;
        ctl->track.keys = track->keys;
    } else {
        ctl->track = defaultMorphTrack;
    }
}

void selectMorphTrack(void* effect, int category, int animation) {
    MorphEffect* act = effect;
    s8 id;
    MorphTrackState* ctl = &act->ctl;

    id = act->seqTables[category][animation];
    if (act->cur != -0x80 && id == act->cur) {
        return;
    }
    selectTrack(ctl, act, id);
    initMorphTrackState(ctl);
    if (ctl != NULL) {
        ctl->dirtyBuffers = 3;
    }
    if (ctl != NULL) {
        ctl->newKeyBuffers = 3;
    }
    act->cur = id;
}

void bindMorphFile(void* file, void* effect) {
    MorphEffect* act = effect;
    MorphTrackState* ctl;
    u32 i;

    if (file == NULL || effect == NULL) {
        return;
    }
    if (act->header == NULL) {
        return;
    }

    act->file = file;
    act->header->tracks = (EffectTrack**)((u8*)act->header + (uptr)act->header->tracks);
    act->header->categories = (s8**)((u8*)act->header + (uptr)act->header->categories);
    act->tracks = act->header->tracks;
    for (i = 0; i < act->header->trackCount; i++) {
        act->tracks[i] = (EffectTrack*)((u8*)act->header + (uptr)act->tracks[i]);
    }
    act->categories = act->header->categories;
    for (i = 0; i < act->header->categoryCount; i++) {
        act->categories[i] = (s8*)((u8*)act->header + (uptr)act->categories[i]);
        act->seqTables[i] = act->categories[i];
    }

    ctl = &act->ctl;
    initMorphTrackState(ctl);
    ctl->track = defaultMorphTrack;
    act->cur = -0x80;
    act->enabled = TRUE;
}

void fn_80026130(void) {
    return;
}
