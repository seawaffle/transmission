// The look: ink on paper for a track, light on black for the whole set, small type on a fixed grid.
#pragma once

#include "player.hpp"

namespace machines {

const char *letter(char ch);                            // of the small lettering: five rows, each 0-7, the left pixel 4
int tiny(enaga::Canvas &c, int x, int y, const char *text, int grey);          // 3 x 5; returns the x after it
int tiny_width(const char *text);

// Small type over a picture: each dot is dark or light against what is under it. Upright, or reading up the screen.
int over(enaga::Canvas &c, int x, int y, const char *text, bool up = false, int dark = 0, int light = 15);
void over_text(enaga::Canvas &c, int x, int y, const char *text, int scale = 1);       // the big type, the same way

// The set as a gong cycle: a ring a track, each turning at its own pace under one hand at the top. A bar under the hand
// strikes. Paper; (x, y) its middle.
void draw_cycle(enaga::Canvas &c, const Player &p, int x, int y, int chosen);
void dashes(enaga::Canvas &c, int x0, int y0, int x1, int y1, int grey);
void cross(enaga::Canvas &c, int x, int y, int grey);

struct Knobs {                                          // the bottom strip
    const char *name[4] = {};
    char value[4][8] = {};
    float part[4] = {};                                 // the value's place in its range, 0-1
    int hot = -1;                                       // just turned
};
void draw_knobs(enaga::Canvas &c, const Knobs &k, bool paper);

void draw_trail(enaga::Canvas &c, const Link &link, int y, int h, uint32_t only, bool paper);   // what just got through

}  // namespace machines
