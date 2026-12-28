// What is kept on the card: the set as it plays, its sixteen scenes, and its name. Every setting is stored beside a number
// of its own, so a file made before a setting existed, or after one is gone, still loads.
#pragma once

#include "params.hpp"

namespace machines {

struct Project {
    static constexpr int kScenes = 16, kName = 8;
    static constexpr uint32_t kMaxBytes = 16 * 1024;
    enum Result { kGood, kNotOne, kNewer };             // read()'s: fine, not a project or damaged, from a later version

    State now, scenes[kScenes];
    uint32_t stored = 0;                                // which scenes hold something, a bit each
    int at_scene = -1;
    char name[kName + 1] = {};                          // empty: never saved under one

    uint32_t write(uint8_t *out, uint32_t max) const;   // the bytes written, or 0: no room
    Result read(const uint8_t *in, uint32_t bytes);     // on failure what it held is undefined
};
uint32_t sum(const uint8_t *data, uint32_t bytes);      // to tell two apart, and a damaged file

}  // namespace machines
