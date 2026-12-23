#ifndef __FILE_DVDSYS_H_
#define __FILE_DVDSYS_H_

#include "mssbTypes.h"

void* manageFileReadingProcess(void* arg);

void* ARAMTransfer(void* file, s32 destination, s32 mode, s32 aram);

#endif // !__FILE_DVDSYS_H_
