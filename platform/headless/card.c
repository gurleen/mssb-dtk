/* Memory cards: both slots are empty. */
#include "platform.h"
#include "Dolphin/card.h"

#define NO_CARD { return CARD_RESULT_NOCARD; }

void CARDInit() { }
s32 CARDProbeEx(s32 channel, s32* size, s32* sectorSize) NO_CARD
s32 CARDMount(s32 channel, CARDMemoryCard* work, CARDCallback detach) NO_CARD
s32 CARDMountAsync(s32 channel, CARDMemoryCard* work, CARDCallback detach, CARDCallback attach) NO_CARD
s32 CARDUnmount(s32 channel) NO_CARD
s32 CARDCheck(s32 channel) NO_CARD
s32 CARDCheckAsync(s32 channel, CARDCallback callback) NO_CARD
s32 CARDFormat(s32 channel) NO_CARD
s32 CARDFormatAsync(s32 channel, CARDCallback callback) NO_CARD
s32 CARDOpen(s32 channel, char* name, CARDFileInfo* file) NO_CARD
s32 CARDClose(CARDFileInfo* file) NO_CARD
s32 CARDCreate(s32 channel, char* name, u32 size, CARDFileInfo* file) NO_CARD
s32 CARDCreateAsync(s32 channel, char* name, u32 size, CARDFileInfo* file, CARDCallback callback) NO_CARD
s32 CARDDelete(s32 channel, char* name) NO_CARD
s32 CARDDeleteAsync(s32 channel, const char* name, CARDCallback callback) NO_CARD
s32 CARDRead(CARDFileInfo* file, void* data, s32 length, s32 offset) NO_CARD
s32 CARDReadAsync(CARDFileInfo* file, void* data, s32 length, s32 offset, CARDCallback callback) NO_CARD
s32 CARDWrite(CARDFileInfo* file, void* data, s32 length, s32 offset) NO_CARD
s32 CARDWriteAsync(CARDFileInfo* file, void* data, s32 length, s32 offset, CARDCallback callback) NO_CARD
s32 CARDGetStatus(s32 channel, s32 file, CARDStat* status) NO_CARD
s32 CARDSetStatus(s32 channel, s32 file, CARDStat* status) NO_CARD
s32 CARDSetStatusAsync(s32 channel, s32 file, CARDStat* status, CARDCallback callback) NO_CARD
s32 CARDSetAttributes(s32 channel, s32 file, u8 attributes) NO_CARD
s32 CARDSetAttributesAsync(s32 channel, s32 file, u8 attributes, CARDCallback callback) NO_CARD
s32 CARDFreeBlocks(s32 channel, s32* bytes, s32* files) NO_CARD
s32 CARDGetSerialNo(s32 channel, u64* serial) NO_CARD
s32 CARDGetResultCode(s32 channel) NO_CARD
s32 CARDGetXferredBytes(s32 channel) { return 0; }
