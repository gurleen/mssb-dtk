/* ARAM: a 16 MB array. A transfer is finished when the request returns. */
#include "platform.h"
#include "Dolphin/ar.h"
#include "Dolphin/os.h"

#define ARAM_SIZE 0x1000000
#define ARAM_USER_BASE 0x4000

static u8 aram[ARAM_SIZE] ATTRIBUTE_ALIGN(32);

void* aramPointer(u32 address, u32 size) {
    if (address > ARAM_SIZE || size > ARAM_SIZE - address) {
        platformPanic("ARAM access out of range: %x, %x bytes", address, size);
    }
    return aram + address;
}

u32 ARInit(u32* stack, u32 count) { return ARAM_USER_BASE; }
void ARQInit() { }
void ARQFlushQueue(void) { }
void ARQSetChunkSize(u32 size) { }
int ARQRemoveOwnerRequest(int owner) { return 0; }

void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, u32 source, u32 destination, u32 length, ARQCallback callback) {
    if (type == ARQ_TYPE_MRAM_TO_ARAM) {
        __memcpy(aramPointer(destination, length), (void*)source, length);
    } else {
        __memcpy((void*)destination, aramPointer(source, length), length);
    }
    if (callback != NULL) {
        callback((u32)request);
    }
}
