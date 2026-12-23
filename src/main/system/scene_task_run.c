#include "main/system/scene_task_run.h"
#include "main/system/scene_task_list.h"

// Local view of DrawingSceneStruct: the stepper calls each item's func with a
// pointer to caller-stack scratch, so here the callback type carries that arg.
typedef struct DrawScriptItem {
    /* 0x00 */ void (*func)(void *);
    /* 0x04 */ struct DrawScriptItem *prev;
    /* 0x08 */ struct DrawScriptItem *next;
} DrawScriptItem;

// Every task is a void(void) function, so the pointer is only passed where the original code does it.
#ifdef __MWERKS__
#define RUN_TASK(item, scratch) (item)->func(scratch)
#else
#define RUN_TASK(item, scratch) ((DrawingSceneStruct *)(item))->func()
#endif

// .text:0x800B0CB8 size:0x70
void runSceneTasks(void) {
    u32 rootScratch[5];
    u32 itemScratch[5];
    DrawScriptItem *item;

    currentDrawingItem = &relLoaderNode;
    RUN_TASK((DrawScriptItem *)&relLoaderNode, rootScratch);
    item = (DrawScriptItem *)&DSS_Head1[DrawingStructArray_Count2 * 2];
    do {
        currentDrawingItem = (DrawingSceneStruct *)item;
        RUN_TASK(item, itemScratch);
        item = item->next;
    } while (item != NULL);
}
