/* OSTicksToCalendarTime of libs/Dolphin/src/os/OSTime.c. The clock itself is in vi.c. */
#define OSGetTime libraryOSGetTime
#define OSGetTick libraryOSGetTick
#include "Dolphin/os.h"
#undef OS_BUS_CLOCK
#define OS_BUS_CLOCK 162000000u /* the console keeps it in low memory */
#include "../../libs/Dolphin/src/os/OSTime.c"
