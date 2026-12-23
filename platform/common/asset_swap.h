#ifndef ASSET_SWAP_H
#define ASSET_SWAP_H

#include "types.h"

/*
 * Converts a file of the disc from the console's byte order to the host's, in place. Call it once for each load,
 * after the file is unpacked and before the game sees it. Does nothing on a big-endian host.
 *
 * diskOffset is the place of the file in the archive `disk` ("ZZZZ.dat"), also for a file that came through ARAM.
 * OSPanic is called for an offset that is not in asset_types.inc and for a file that does not fit its type.
 * Not reentrant.
 *
 * These parts keep the disc's order. Whoever reads them has to swap:
 * - Texture pixels and palettes. IA8, RGB565 and RGB5A3 texels, all palette entries and the two colours at the start
 *   of a CMPR block are big-endian u16.
 * - Display lists. They are bytes for the graphics chip: vertex counts and 16-bit indices are big-endian. The vertex
 *   arrays that the indices point into (positions, normals, colours, texture coordinates) ARE converted, because
 *   skinning and morphing work on them. A renderer reads big-endian indices and host-order arrays.
 * - Sound: only the offsets and sizes at the start of a file are converted, not the MusyX data.
 * - Movies. The game streams them, so they never come here.
 *
 * Bit-fields are moved to where Clang puts them on a little-endian target with the fields declared in the same order
 * as for the console. See assetBits in asset_swap.c for the one exception.
 */
void assetToHost(void* data, u32 size, u32 diskOffset, const char* disk);

#endif
