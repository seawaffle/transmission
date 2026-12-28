#include "disc.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

#include "grain.hpp"

namespace machines {

using namespace enaga;

namespace {
constexpr int kNone = 255;
// The circles BLOOM grows through: their middles and radii.
constexpr uint8_t kMid[] = {5, 11, 19, 29, 41, 54, 68, 86}, kRad[] = {3, 6, 10, 15, 21, 27, 33, 40};
}  // namespace

void Disc::cut() {
    for (int y = 0; y < kHigh; y++) for (int x = 0; x <= 2 * kRound; x++) {
        const float dx = float(x - kRound), dy = float(y) - float(kMiddle), r = dsp::sqrt(dx * dx + dy * dy);
        far_[y][x] = r > kRound - .3f ? uint8_t(kNone) : uint8_t(r * 3);
        // Its angle: near enough to the arctangent.
        const float u = dsp::abs(dx), v = dsp::abs(dy), most = u > v ? u : v, q = most > 0 ? (u > v ? v : u) / most : 0;
        float a = q * (.9724f - .1919f * q * q) * (256 / 6.2831853f);
        if (v > u) a = 64 - a;
        if (dx < 0) a = 128 - a;
        if (dy < 0) a = 256 - a;
        turn_[y][x] = uint8_t(int(a + .5f));
    }
    ready_ = true;
}

void Disc::draw(Canvas &c, const Link &link, int track, const TrackState &t, uint32_t ms) {
    if (!ready_) cut();
    const Link::Doing now = link.doing(track);
    const int kind = t.v[kTrick], depth = t.v[kDeep];
    const bool at_it = now.kind == kind && kind != kNoTrick, plain = kind != kNoTrick && !at_it && link.playing(track);      // CHANCE left this one alone
    float gone = float(ms - ms_) * .001f;
    ms_ = ms;
    const bool other = track != track_ || kind != kind_;
    if (gone > .2f) gone = .2f;
    // What it should look like, and how it gets there.
    const int moved = (depth * 8 + 50) / 100;           // pitches that take part
    const bool struck = now.strikes != strikes_ && !other;
    strikes_ = now.strikes;
    track_ = track; kind_ = kind;
    if (struck) { jump_ = 1; if (kind == kSpill) for (float &s : shift_) s = 0; if (at_it) stuck_ = 0; }
    jump_ -= gone * 7; if (jump_ < 0) jump_ = 0;
    const float soon = other ? 1 : 1 - dsp::exp(-gone * 14), late = other ? 1 : 1 - dsp::exp(-gone * 5);
    for (int k = 0; k < 8; k++) {
        const int turn = at_it ? now.turn[k] : k, from = 8 - moved;
        const float to = plain || turn < from ? 0 : float(turn - from + (moved == 8 ? 0 : 1)) * 6.4f;
        const bool out = !at_it || now.far * 8 >= float(turn < from ? 0 : turn - from + (moved == 8 ? 0 : 1));
        shift_[k] += ((out ? to : 0) - shift_[k]) * soon;
    }
    open_ = at_it ? now.far < 1 ? now.far : 1 : open_ + (1 - open_) * late;
    const float hung = plain ? 0 : !at_it ? 90 : now.far > 0 ? 90 : 0;
    stuck_ += hung > stuck_ ? at_it ? (gone * 210 < hung - stuck_ ? gone * 210 : hung - stuck_) : (hung - stuck_) * late : (hung - stuck_) * soon;
    if (at_it && now.far > 0) scroll_ += gone * 26;
    const int got = link.got(track);
    ink_ += ((now.kind || link.playing(track) ? float(got) / float(got + 3) : .55f) - ink_) * (1 - dsp::exp(-gone * 6));

    const uint8_t (*const grained)[256] = grain();
    const uint32_t spun = link.spun(track) >> 9;        // half a turn a second at full speed
    const uint8_t outer = uint8_t(spun), inner = uint8_t(64 - spun * 3 / 2);
    const int worn = 168 + int(ink_ * 84), rim = 3 * (kRound - int(jump_ * 3));
    const int piece = 5 + t.v[kSpan], stick = kRound + 18;                      // HANG: how wide what it sticks on is
    const int left = kind == kNoTrick ? 24 : kind == kBloom ? 46 : 0;          // where the whole disc is
    auto black = [&](int x, int y) {                    // of the disc itself, x from its left edge
        if (x < 0 || x > 2 * kRound) return false;
        const int r = far_[y][x];
        if (r > rim || r < 8) return false;
        if (r > 80 && r < 87) return uint8_t(turn_[y][x] - outer) < 26;        // its rings have a gap, and that is how one sees it turn
        if (r > 39 && r < 46) return uint8_t(turn_[y][x] - inner) < 40;
        return true;
    };
    const int keep = 8 - moved;
    for (int y = 0; y < kHigh; y++) {
        uint8_t row[kWide];
        memset(row, 0, sizeof row);
        if (kind == kSpill) {
            const int s = int(shift_[7 - y * 8 / kHigh] + .5f);
            for (int x = 0; x < kWide; x++) row[x] = black(x - s, y) ? 1 : y % 3 == 0 && s > 2 && black(x, y) ? 2 : 0;
        } else if (kind == kHang) {
            const int end = stick + int(stuck_), roll = int(scroll_);
            for (int x = 0; x < kWide; x++) row[x] = x < stick ? black(x, y) : x < end ? black(stick - piece + (x - stick + roll) % piece, y) : black(x, y);
        } else {
            if (kind == kBloom) {
                const float in = float(keep) + open_ * float(8 - keep);
                for (int k = keep > 6 ? 6 : keep; k < 7 && float(k) < in + .001f; k++) {
                    const int dy = y - kMiddle, r2 = kRad[k] * kRad[k] - dy * dy, white = (kRad[k] + 2) * (kRad[k] + 2) - dy * dy;
                    if (white <= 0) continue;
                    const int w = int(dsp::sqrt(float(white))), b = r2 > 0 ? int(dsp::sqrt(float(r2))) : -1;
                    for (int x = kMid[k] - w < 0 ? 0 : kMid[k] - w; x <= kMid[k] + w && x < kWide; x++) row[x] = x >= kMid[k] - b && x <= kMid[k] + b;
                }
            }
            if (kind != kBloom || open_ >= .99f) for (int x = 0; x <= 2 * kRound && x + left < kWide; x++) {
                const int r = far_[y][x];
                if (kind == kBloom && r == kNone) { if (x < kRound && x + 2 <= 2 * kRound && far_[y][x + 2] != kNone) row[x + left] = 0; continue; }
                if (r != kNone) row[x + left] = black(x, y);
            }
        }
        const uint8_t *g0 = grained[y & 63], *g1 = grained[(y + 23) & 63];
        uint8_t *to = c.data() + (kTop + y) * 128;
        for (int x = 0; x < kWide; x++) {
            if (!row[x]) continue;
            const int w = g0[(uint32_t(x) + strikes_ * 37) & 255];                             // each strike is printed afresh
            if (row[x] == 2) { if (w < 200) to[x] = 7; }
            else if (w < worn) to[x] = 0;
            else if (w < worn + 10) to[x] = 5;
            else if (g1[(x * 2 + 90) & 255] < 60) to[x] = 9;
        }
    }
}

}  // namespace machines
