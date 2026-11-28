// The near tile step on the data-movement CPU that takes a command first, before its
// first thread: the table's mark in the plane near.light cleared (the plane's bytes are
// the command space's, which other commands use).
#pragma once

#include <stdint.h>

#include "near_tile_step.h"

// The mark cleared. True.
template <typename Ctx>
bool near_tile_begin(Ctx& ctx) {
    const uint32_t plane = prism_frame::planes_of(ctx.memory + kFramePlanesAt)
                               .near_light;
    reinterpret_cast<volatile uint32_t*>(plane)[near_tile_step::kNearSeq] = 0;
    return true;
}
