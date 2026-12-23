/* One edge of a module's variables. See modules.c. MODULE is menus or game, EDGE is Start or End. */
#define JOIN(module, part, edge) module##_##part##edge
#define NAME(module, part, edge) JOIN(module, part, edge)

unsigned char NAME(MODULE, data, EDGE)[32] __attribute__((aligned(32))) = {1};
unsigned char NAME(MODULE, bss, EDGE)[32] __attribute__((aligned(32)));
