#include "press.hpp"

#include "grain.hpp"

namespace machines {

using namespace enaga;

void Press::follow(const Link &link, float rate) {
    const uint32_t now = link.slots();
    if (now - seen_ > 120) seen_ = now - 120;
    for (; seen_ != now; seen_++) {
        const Link::Column &from = link.column(int(now - 1 - seen_));
        const bool whole = seen_ % kStep == kStep - 1;
        for (int i = 0; i < kWho; i++) {
            const float v = float(i < 8 ? from.share[i] : from.space) * (1 / 15.0f);
            half_[i] += v * (1.0f / kStep);
            if (i < 8) hungry_[i] += ((link.asking(i) && !from.share[i] ? 1.0f : 0.0f) - hungry_[i]) * .16f;
            if (!whole) continue;
            float &a = soft_[i][0], &b = soft_[i][1];
            a += (half_[i] - a) * .42f;
            b += (a - b) * .42f;
            if (i < 8) {                                // how much it got, not only what part: when there is room for all, all are full
                float x = half_[i] * rate * (1 / 6.8f), &p = full_[i][0], &q = full_[i][1];
                x = x / (1 + .25f * x);
                x = x > .86f ? .86f : x;
                p += (x - p) * .42f;
                q += (p - q) * .42f;
                got_[seen_ / kStep % kPast][i] = uint8_t(255 * q);
            }
            half_[i] = 0;
            part_[seen_ / kStep % kPast][i] = uint8_t(255 * (b > 1 ? 1 : b));
            if (i < 8) want_[seen_ / kStep % kPast][i] = uint8_t(255 * hungry_[i]);
        }
    }
}

void Press::draw(Canvas &c, int track) {
    const uint8_t (*const grained)[256] = grain();
    // Where things are in each column, in 16ths of a pixel.
    int16_t band[kWide], above[kWide], below[kWide], up[kWide], down[kWide];
    uint8_t fray[kWide], worn[kWide], lost[kWide];
    const uint32_t from = seen_ / kStep - kWide;
    float bend_up = 0, bend_down = 0;
    for (int x = -16; x < kWide; x++) {                 // from a little before the page, so that the bends have settled
        const uint8_t *p = part_[(from + uint32_t(x)) % kPast];
        int a = p[8] / 2, b = a, side = 0;              // SPACE leans on it from both sides, the tracks by turns
        for (int i = 0; i < 8; i++) if (i != track) { (side & 1 ? b : a) += p[i]; side++; }
        bend_up += (float(a) - bend_up) * .3f; bend_down += (float(b) - bend_down) * .3f;
        if (x < 0) continue;
        const int own = got_[(from + uint32_t(x)) % kPast][track], hungry = want_[(from + uint32_t(x)) % kPast][track];
        band[x] = int16_t(own ? 14 + own * kHigh * 16 * 46 / 25500 : 9);
        const int room = kHigh * 8 - band[x] - 52;
        above[x] = int16_t(a * kHigh * 16 * 62 / 25500 > room ? room : a * kHigh * 16 * 62 / 25500);
        below[x] = int16_t(b * kHigh * 16 * 62 / 25500 > room ? room : b * kHigh * 16 * 62 / 25500);
        up[x] = int16_t(bend_up * .88f); down[x] = int16_t(bend_down * .88f);
        const int thin = own * 2 > 255 ? 0 : 255 - own * 2;
        fray[x] = uint8_t(own ? 24 + thin * 40 / 255 : 0);
        worn[x] = uint8_t(own ? 250 - thin * 68 / 255 - (own > 110 ? (own - 110) * 36 / 109 : 0) : 255);     // the widest is the worst printed
        lost[x] = uint8_t(own < 34 ? hungry : 0);
    }
    for (int y = 0; y < kHigh; y++) {
        const uint8_t *g0 = grained[y & 63], *g1 = grained[(y + 19) & 63], *g2 = grained[(y + 41) & 63];
        const bool top = y < kHigh / 2;
        const int off = (top ? kHigh * 8 - 8 - y * 16 : y * 16 + 8 - kHigh * 8), in = (top ? y : kHigh - 1 - y) * 16;
        const int16_t *edge = top ? above : below, *bend = top ? up : down;
        uint8_t *to = c.data() + (kTop + y) * 128;
        for (int x = 0; x < kWide; x++) {
            const uint32_t k = from + uint32_t(x);
            const int a = g0[k & 255], b = g1[(k + 90) & 255], reach = edge[x] + ((b - 128) >> 2);
            if (in < reach) {                           // the others: lines, thicker where they press
                const int deep = reach - in, line = 20 + (deep < 224 ? (224 - deep) * 26 >> 8 : 0);
                if (((in + bend[x]) & 63) < line) to[x] = b > 200 ? 9 : 6;
            }
            const int half = band[x] + ((a - 128) * fray[x] >> 7);
            const int w = g2[(k + 33) & 255];
            if (off < half && w <= worn[x]) to[x] = w > worn[x] - 14 && half > 220 ? 4 : 0;           // thin before it is through
            else if (lost[x] && off < 128 && w < (lost[x] * (128 - off) >> 8)) to[x] = 1;     // it asked, and this is all there is of it
        }
    }
}

}  // namespace machines
