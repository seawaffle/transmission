// RATE wanders when nobody has touched it for a minute of playing: slowly, to about half or double of where it was left, and
// never out of 2 to 20 kbps. Left above that, it stays. A hand on it stops it where it is. Main context.
#pragma once

#include <stdint.h>

namespace machines {

class Roam {
public:
    static constexpr float kWait = 60, kIn = 60, kFar = 26;                      // seconds before it goes, and to full stride; RATE's steps
    static constexpr int kTop = 80;                     // RATE at 20 kbps
    void start(uint32_t seed) { seed_ = seed; }
    float at(int left, bool playing, uint32_t ms);      // every frame. left: where the hand left it. Gives where it is
    void touched() { gone_ = 0; }
private:
    float smooth(float x, uint32_t seed) const;
    float gone_ = 0;                                    // seconds played since
    int left_ = -1;
    uint32_t ms_ = 0, seed_ = 1;
};

}  // namespace machines
