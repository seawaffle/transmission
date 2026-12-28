// The grain of the ink: streaks along the way a sheet moves, in patches. Every value is as common as any other. 64 rows
// of 256, and it repeats both ways.
#pragma once

#include <stdint.h>

namespace machines {

const uint8_t (*grain())[256];                          // woven the first time. Main context

}  // namespace machines
