// The near tile step of the tile thread: near_tile_compute on the compute CPUs,
// near_tile_begin on the data-movement CPUs.
#pragma once

#include "near_tile_step.h"

#if defined(COMPILE_FOR_TRISC)
#include "compute.hpp"
#else
#include "begin.hpp"
#endif
