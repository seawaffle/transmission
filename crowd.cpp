#include "crowd.hpp"

#include "draw.hpp"
#include "grain.hpp"

namespace machines {

using namespace enaga;

namespace {

// The columns of a number stretched to a width: for each, which digit and which of its three, or none between digits.
void columns(int digits, int wide, uint8_t *to) {
    const int gap = digits > 1 ? wide < 24 ? 1 : 3 : 0;
    const float each = float(wide - gap * (digits - 1)) / float(digits);
    for (int x = 0; x < wide; x++) {
        const int d = digits > 1 && float(x) >= each + float(gap) ? 1 : 0;
        const float u = (float(x) + .5f - float(d) * (each + float(gap))) / each;
        to[x] = u < 1 ? uint8_t(d * 3 + int(u * 3)) : uint8_t(255);
    }
}

}  // namespace

void Crowd::stretch(const int *count, float *cuts, float whole, float least) const {
    float sum = 0, at = 0;
    for (int i = 0; i < 4; i++) sum += .12f + float(count[i]);
    for (int i = 0; i < 4; i++) {
        at += least + (whole - 4 * least) * (.12f + float(count[i])) / sum;
        cuts[i + 1] = begun_ ? cuts[i + 1] + (at - cuts[i + 1]) * .22f : at;
    }
}

void Crowd::draw(Canvas &c, const One *tracks, uint32_t stored, uint32_t now) {
    const uint8_t (*const grained)[256] = grain();
    int across[4] = {}, down[4] = {};
    for (int t = 0; t < 8; t++) {
        const One &k = tracks[t];
        if (k.at >= 0) { across[k.at % 4]++; down[k.at / 4]++; }
        if (!begun_) { at_[t] = k.at; in_[t] = 1; strikes_[t] = k.strikes; }
        if (k.at != at_[t]) { at_[t] = k.at; in_[t] = 0; }
        if (k.strikes != strikes_[t]) { strikes_[t] = k.strikes; jump_[t] = (k.strikes & 1 ? 1.0f : -1.0f) * (2 + 6 * k.loud); light_[t] = 1; }
        in_[t] = in_[t] > .88f ? 1 : in_[t] + .12f;
    }
    stretch(across, across_, kWide + kGap, 13);
    stretch(down, down_, kHigh + kGap, 10);
    begun_ = true;
    for (int place = 0; place < 16; place++) {
        const int x0 = int(across_[place % 4] + .5f), y0 = int(down_[place / 4] + .5f);
        const int wide = int(across_[place % 4 + 1] + .5f) - x0 - kGap, high = int(down_[place / 4 + 1] + .5f) - y0 - kGap;
        if (wide < 3 || high < 5) continue;
        const int number = place + 1, digits = number > 9 ? 2 : 1;
        const char *const glyph[2] = {letter(char('0' + (digits > 1 ? 1 : number))), letter(char('0' + number % 10))};
        uint8_t column[kWide];
        columns(digits, wide, column);
        const uint8_t rest = stored >> place & 1u ? 6 : 3;
        for (int y = 0; y < high; y++) {
            const int t = y * 8 / high, row = y * 5 / high;
            const One &k = tracks[t];
            const bool here = k.at == place, soon = !here && k.going == place && (now / 130 & 1);
            const int shift = here ? int(jump_[t]) : 0, lit = soon ? 10 : k.still ? 9 : 12 + int(3 * light_[t] + .5f);
            const int come = here ? int(in_[t] * float(wide)) : soon ? wide : 0;            // the strips come in from either side by turns
            const uint8_t *g = grained[(y + 11 + place * 5) & 63];
            uint8_t *to = c.data() + (kTop + y0 + y) * 128 + x0;
            for (int x = 0; x < wide; x++) {
                const bool on = (t & 1 ? wide - 1 - x : x) < come;
                const int from = on ? x - shift : x;
                if (from < 0 || from >= wide) continue;
                const int k3 = column[from];
                if (k3 == 255 || !((glyph[k3 / 3][row] - '0') >> (2 - k3 % 3) & 1)) continue;
                if (!on) { to[x] = rest; continue; }
                const int w = g[(from + 60) & 255];
                if (w < 240) to[x] = uint8_t(w > 230 ? lit / 2 : lit);
            }
            if (here && come < wide) to[t & 1 ? wide - 1 - come : come] = 15;
        }
    }
    for (int t = 0; t < 8; t++) { jump_[t] *= .62f; light_[t] *= .86f; }
}

}  // namespace machines
