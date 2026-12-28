// PROJECT's page: its name, as large as it goes. Hollow until there is a file, solid while the file is as the set is, worn when
// the set has changed since. It is cut into sixteen strips, one a sixteenth, and a light runs across in time; SWING widens
// every other strip at the cost of the next, as it does the steps. Main context.
#pragma once

#include <enaga/app.hpp>

namespace machines {

class Plate {
public:
    static constexpr int kTop = 12, kHigh = 79, kWide = 128, kStrips = 16;
    // name: "" when it has never been saved. swing: 0 to 100. tick: 96 a quarter note, or -1 when stopped.
    void draw(enaga::Canvas &c, const char *name, bool changed, int swing, int tick);
private:
    void print(const char *name, int swing);
    static int edge(int strip, int swing) { return strip & 1 ? strip * 8 + (swing * 4 + 50) / 100 : strip * 8; }   // where one begins
    char name_[9] = {};
    int swing_ = -1, filled_ = 0;                       // filled: columns inked so far, once it has a file
    float worn_ = 0;                                    // 0 to 1
    bool begun_ = false;
    uint8_t page_[kHigh][kWide] = {};                   // 0 nothing, 1 inside a letter, 2 at its edge
};

}  // namespace machines
