// The processor's own counter: 372 million a second, round again every 11.5 s. It stands still while the processor sleeps, so it
// can time a piece of work but not the time between two.
#pragma once

#include <stdint.h>

constexpr uint32_t kCyclesPerMs = 372000;

inline uint32_t cycles() {
#ifdef __TMS320C6X__
    uint32_t t;
    __asm__ volatile("mvc .s2 TSCL,%0" : "=b"(t));
    return t;
#else
    return 0;
#endif
}
