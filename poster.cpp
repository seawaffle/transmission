#include "poster.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

#include "draw.hpp"
#include "grain.hpp"

namespace machines {

using namespace enaga;

namespace {

// Where the names are broken, so that their letters fill the page.
const char *const kLines[kForms][3] = {{"INTER", "LOCK", nullptr}, {"DU", "ET", nullptr}, {"SWA", "RM", nullptr}, {"PRO", "CESS", "ION"}, {"CAS", "CADE", nullptr}, {"FA", "ULT", nullptr}, {"ISL", "ANDS", nullptr}};

// One set's poster: a crop of its word, by its seed.
struct Crop {
    int form;
    float zoom, left, top;
    bool reversed;
    uint32_t seed;
    Crop(int f, uint32_t s) : form(f), seed(s) {
        zoom = 1 + .0011f * float(hash(3, 1));          // 1 to 1.28: part of it is off the page, never so much that it can't be read
        left = float(hash(4, 1)) * .502f * (1 - 1 / zoom);
        top = float(hash(5, 1)) * .357f * (1 - 1 / zoom);
        reversed = hash(6, 1) < 70;
    }
    int hash(int a, int b) const { uint32_t h = seed + uint32_t(a) * 374761393u + uint32_t(b) * 668265263u; h = (h ^ h >> 13) * 1274126177u; return int((h ^ h >> 16) & 255); }
    // Whether there is ink of the plain word at a place, 128 x 91.
    bool word(float u, float v) const {
        const char *const *lines = kLines[form];
        const int count = lines[2] ? 3 : 2;
        const float high = 93.0f / float(count);
        if (u < 0 || v < 0 || u >= 128) return false;
        const int line = int(v / high);
        if (line >= count) return false;
        const float y = (v - float(line) * high) / (high - 2);
        if (y >= 1) return false;
        int n = 0;
        while (lines[line][n]) n++;
        const float wide = (128 - 3 * float(n - 1)) / float(n);
        const int k = int(u / (wide + 3));
        const float x = (u - float(k) * (wide + 3)) / wide;
        if (k >= n || x >= 1) return false;
        return ((letter(lines[line][k])[int(y * 5)] - '0') >> (2 - int(x * 3))) & 1;
    }
    bool at(int px, int py) const {
        float x = float(px) / zoom + left, y = float(py) / zoom + top;
        bool flip = reversed;
        switch (form) {
        case kInterlock: if ((int(x) + (hash(1, 0) & 7)) / 8 & 1) { y += 45; if (y >= 91) y -= 91; } break;      // teeth: the lines change places
        case kDuet: { const float half = 40 + float(hash(1, 0)) * .19f; if (x > half) flip = !flip; if (x > half - 2 && x <= half) return false; } break;
        case kSwarm: { const int a = int(x) / 16, b = int(y) / 13; x += float(hash(a, b) % 13 - 6); y += float(hash(b, a + 9) % 11 - 5); } break;
        case kProcession: y = (y - 45) / (.35f + .65f * x / 128) + 45; break;                                    // from far off
        case kCascade: x -= float(int(y) / 13 * 7 - 21); break;
        case kFault: {
            const float a = 22 + float(hash(1, 0)) * .06f, b = 52 + float(hash(2, 0)) * .06f;
            if ((y > a - 2 && y < a) || (y > b - 2 && y < b)) return false;
            if (y >= b) x += 12; else if (y >= a) x -= 24;
            break;
        }
        default: if ((int(x) + hash(1, 0) % 43) % 43 < 7 || (int(y) + hash(2, 0) % 46) % 46 < 6) return false;                             // ISLANDS: water between
        }
        return word(x, y) != flip;
    }
};

}  // namespace

void Poster::print(int band, const Band &b) {
    const Crop crop(b.form, b.seed);
    for (int y = from(band); y < from(band + 1); y++) for (int x = 0; x < kWide; x++) new_[y][x] = crop.at(x, y);
    form_[band] = b.form;
    seed_[band] = b.seed;
}

void Poster::draw(Canvas &c, const Band *bands) {
    const uint8_t (*const grained)[256] = grain();
    if (!begun_) for (int i = 0; i < kBands; i++) { form_[i] = 255; out_[i] = kWide; strikes_[i] = bands[i].strikes; }
    bool printed = false;                               // one band a frame: together they would hold the screen up
    for (int i = 0; i < kBands; i++) {
        const Band &b = bands[i];
        if (!b.locked) track_[i] = b.track;
        if (!printed && (b.form != form_[i] || b.seed != seed_[i]) && !(b.locked && b.track == track_[i] && form_[i] != 255)) { track_[i] = b.track; print(i, b); out_[i] = 0; printed = true; }
        if (b.strikes != strikes_[i]) {                 // it jumps, one way and the other by turns
            strikes_[i] = b.strikes;
            jump_[i] = (b.strikes & 1 ? 1.0f : -1.0f) * (2 + 9 * b.loud);
            light_[i] = 1;
        }
        // A new band is pulled in from the side, the bands by turns from either.
        const int before = out_[i], now = before + 12 > kWide ? kWide : before + 12;
        for (int y = from(i); y < from(i + 1); y++) for (int x = before; x < now; x++) { const int k = i & 1 ? kWide - 1 - x : x; page_[y][k] = new_[y][k]; }
        out_[i] = uint8_t(now);
        const int shift = int(jump_[i]), shade = b.mute ? 4 : 11 + int(4 * light_[i] + .5f);
        for (int y = from(i); y < from(i + 1); y++) {
            const uint8_t *g = grained[(y * 1 + 11) & 63], *from_ = page_[y];
            uint8_t *to = c.data() + (kTop + y) * 128;
            for (int x = 0; x < kWide; x++) {
                const int k = x - shift;
                if (k < 0 || k >= kWide || !from_[k]) continue;
                const int w = g[(k + 60) & 255];
                if (w < 240) to[x] = uint8_t(w > 230 ? shade / 2 : shade);
            }
            if (now < kWide) { const int k = i & 1 ? kWide - 1 - now : now; to[k] = 15; if (k + 1 < kWide) to[k + 1] = 15; }
        }
        if (b.locked) {
            const int top = kTop + from(i), high = from(i + 1) - from(i);
            const char number[] = {char('1' + i), 0};
            c.rect(0, top, 13, high, 0);
            c.rect(0, top, 12, high, b.mute ? 6 : 15);
            tiny(c, 5, top + 3, number, 0);
        }
        jump_[i] *= .62f;
        light_[i] *= .86f;
    }
    begun_ = true;
}

}  // namespace machines
