#include "plate.hpp"

#include <enaga/string.h>

#include "draw.hpp"
#include "grain.hpp"

namespace machines {

using namespace enaga;

void Plate::print(const char *name, int swing) {
    const char *const shown = name[0] ? name : "NONAME";
    const int all = int(strlen(shown)), first = !name[0] ? 2 : all < 4 ? all : all / 2, lines = first < all ? 2 : 1;
    // Where each column looks: the strips as they are when there is no swing.
    uint8_t from[kWide];
    for (int i = 0; i < kStrips; i++) {
        const int x0 = edge(i, swing), wide = edge(i + 1, swing) - x0;
        for (int x = 0; x < wide; x++) from[x0 + x] = uint8_t(i * 8 + (2 * x + 1) * 8 / (2 * wide));
    }
    for (int line = 0; line < lines; line++) {
        const char *const text = shown + (line ? first : 0);
        const int count = line ? all - first : first, high = lines > 1 ? (kHigh - 3) / 2 : kHigh, y0 = line * (high + 3);
        const float wide = float(kWide - 3 * (count - 1)) / float(count);
        for (int x = 0; x < kWide; x++) {
            const int k = int((float(from[x]) + .5f) / (wide + 3));
            const float u = (float(from[x]) + .5f - float(k) * (wide + 3)) / wide;
            const char *const rows = k < count && u < 1 ? letter(text[k]) : "00000";
            for (int y = 0; y < high; y++) page_[y0 + y][x] = uint8_t((rows[y * 5 / high] - '0') >> (2 - int(u < 1 ? u * 3 : 0)) & 1);
        }
        if (line) for (int y = high; y < y0; y++) for (int x = 0; x < kWide; x++) page_[y][x] = 0;
    }
    for (int y = 0; y < kHigh; y++) for (int x = 0; x < kWide; x++) {
        if (page_[y][x] && (!x || !y || x == kWide - 1 || y == kHigh - 1 || !page_[y][x - 1] || !page_[y][x + 1] || !page_[y - 1][x] || !page_[y + 1][x])) page_[y][x] = 2;
    }
}

void Plate::draw(Canvas &c, const char *name, bool changed, int swing, int tick) {
    const bool had = name_[0];
    if (!begun_ || swing != swing_ || strcmp(name, name_)) {
        print(name, swing);
        swing_ = swing;
        int n = 0;
        for (; n < 8 && name[n]; n++) name_[n] = name[n];
        name_[n] = 0;
    }
    if (!begun_) { filled_ = kWide; worn_ = changed ? 1 : 0; }
    if (!name[0]) filled_ = 0;
    else if (!had && begun_) filled_ = 0;               // its first file: the ink runs in from the left
    begun_ = true;
    if (name[0]) filled_ = filled_ + 8 > kWide ? kWide : filled_ + 8;
    worn_ += ((name[0] && changed ? 1.0f : 0.0f) - worn_) * .15f;
    // Long names have thin letters, so less of them goes.
    const int long_name = strlen(name_) > 6, whole = 256 - int(worn_ * (long_name ? 46 : 66) + .5f);
    int now = -1;
    if (tick >= 0) {
        now = tick / 24 % kStrips;
        if ((now & 1) && tick % 24 < 24 * swing / 300) now--;        // the late one hasn't come yet
    }
    const uint8_t (*const grained)[256] = grain();
    for (int i = 0; i < kStrips; i++) {
        const int back = now < 0 ? 99 : (now - i) & (kStrips - 1);
        const uint8_t shade = back == 0 ? 15 : back == 1 ? 13 : back == 2 ? 12 : 11, line = back == 0 ? 15 : 8;
        for (int x = edge(i, swing); x < edge(i + 1, swing); x++) {
            for (int y = 0; y < kHigh; y++) {
                const int here = page_[y][x];
                if (!here) continue;
                uint8_t &to = c.data()[(kTop + y) * 128 + x];
                if (x >= filled_) { if (here == 2) to = line; }
                else if (grained[(y + 7) & 63][(x + 90) & 255] < whole) to = shade;
                else if (grained[(y + 38) & 63][x + 30] > 150) to = 4;
            }
        }
    }
}

}  // namespace machines
