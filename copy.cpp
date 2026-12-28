#include "copy.hpp"

#include <enaga/string.h>

namespace machines {

using namespace enaga;

void Copy::clear() {
    delete[] map_; delete[] start_; delete[] numbers_;
    map_ = nullptr; start_ = nullptr; numbers_ = nullptr;
    frames_ = stored_ = 0;
}

// Slowing, or if it only rings, dying away. The first moments never count: the ear needs the strike to hold on to.
float Copy::apart(const Cast &c, float part) {
    const float slow = 1 - speed_at(c, part), late = part < .12f ? 0 : (part - .12f) / .88f, x = slow > late ? slow : late;
    return part < .04f ? 0 : x > 1 ? 1 : x;
}

bool Copy::make(Mdct &codec, const float *sound, int frames, const Cast &c, const Damage &d, const uint8_t *coarse, bool (*carry_on)()) {
    clear();
    const int n = codec.size(), count = (frames + 3 * n) / n - 1;
    size_ = n;
    for (int i = 0; i < kPace; i++) { const float x = float(i) / kPace; pace_[i] = speed_at(c, x) * (1 - x * x); gone_[i] = apart(c, x); }     // it always comes to rest
    borrows = d.borrow;
    Rng g(c.seed ^ 0x5bd1e995u);
    map_ = new uint16_t[uint32_t(count)];
    start_ = new int[uint32_t(count) + 1];
    static float in[2 * Mdct::kMax], numbers[Mdct::kMax], last[Mdct::kMax];
    static Number best[kLoudest];
    memset(last, 0, sizeof last);
    // Which source frame each played one comes from.
    auto speed = [&](int i) { return speed_at(c, count > 1 ? float(i) / float(count - 1) : 0); };
    auto source = [&](int i) { return i < 0 ? 0 : i >= count ? count - 1 : i; };
    const int strike = 3840 / n + 1;                    // frames that the reorderings leave alone: 80 ms
    const int unit = 2048 / n > 0 ? 2048 / n : 1;       // the bigger reorderings keep their length in time
    int made = 0;
    for (int i = 0; i < count;) {
        int hold = 1;
        if (d.stick > 0) {
            const float s = speed(i), slow = s > .02f ? s : .02f;
            hold = int(d.stick * dsp::exp2(d.slip * dsp::log2(1 / slow)));
            hold = hold < 1 ? 1 : hold > 60 ? 60 : hold;
        }
        for (int j = 0; j < hold && i < count; j++) map_[i++] = uint16_t(made);
        made++;
    }
    if (d.rewind) {
        const int span = (3 + g.below(5)) * unit;
        for (int i = span > strike ? span : strike; i + span <= count; i += span)
            if (g.unit() < .55f) for (int j = 0; j < span; j++) map_[i + j] = map_[i - 1 - j];
    }
    if (d.shuffle) {
        const int span = 2 + g.below(3 * unit + 2);
        for (int i = strike; i + span <= count; i += span)
            for (int j = span - 1; j > 0; j--) {
                const int o = g.below(j + 1);
                const uint16_t t = map_[i + j]; map_[i + j] = map_[i + o]; map_[i + o] = t;
            }
    }
    // The stored frames: each is the first source frame of its hold.
    const int most = d.keep > 0 && d.keep < kLoudest ? d.keep : kLoudest;
    Number *grown = new Number[uint32_t(made * most)];
    if (!map_ || !start_ || !grown) { delete[] grown; clear(); return false; }
    int at = 0, stored = 0;
    const float low = c.lowest * float(n) / 24000;      // its lowest pitch's bin
    const int gate = 5 + g.below(12);
    uint32_t open = g.next() | 1u;
    bool high = false;
    for (int m = 0; m < made; m++) {
        if (carry_on && (n >= 512 || m % 4 == 0) && !carry_on()) { delete[] grown; clear(); return false; }
        start_[m] = stored;
        const int i = source(at);
        int keep = most;
        if (d.keep > 0) {                               // a slowing machine has less to say
            keep = int(float(most) * (.3f + .7f * speed(i)));
            keep = keep < 1 ? 1 : keep;
        }
        for (int j = 0; j < 2 * n; j++) {
            const int s = i * n - n + j;
            in[j] = s >= 0 && s < frames ? sound[s] : 0;
        }
        codec.forward(in, numbers);
        if (d.shift) {
            if (m % 12 == 0) high = g.unit() < .5f;
            if (high && i >= strike) {
                for (int j = n - 1; j >= d.shift; j--) numbers[j] = numbers[j - d.shift];
                for (int j = 0; j < d.shift; j++) numbers[j] = 0;
            }
        }
        if (d.smear)
            for (int j = 0; j < n; j++) {
                const float was = last[j] * .92f;
                if (dsp::abs(numbers[j]) <= dsp::abs(was)) numbers[j] = g.unit() < .5f ? was : -was;
                last[j] = numbers[j];
            }
        const float gone = apart(c, count > 1 ? float(i) / float(count - 1) : 0);
        const bool shut = d.holes && i >= strike && !(open >> ((m / unit) % gate) & 1u);
        // The loudest `keep`, by insertion: the list stays sorted, and most numbers fall at its first compare.
        int have = 0, floor = 0;
        float peak = 0, lift = 1;
        if (d.shed > 0 && gone > 0) {                   // what is left on top comes forward a little; and something always is
            float all = 0, over = 0;
            for (int j = 0; j < n; j++) { const float v = dsp::abs(numbers[j]); all = v > all ? v : all; }
            for (float up = d.shed * gone; up > .1f; up -= .25f) {
                floor = int(low * .8f * dsp::exp2(up));
                over = 0;
                for (int j = floor; j < n; j++) { const float v = dsp::abs(numbers[j]); over = v > over ? v : over; }
                if (over > .012f * all) break;
                floor = 0;
            }
            if (floor) { lift = .6f * all / over; lift = lift < 1 ? 1 : lift > 5 ? 5 : lift; }
        }
        if (d.split > 0 && gone > .05f && keep > 1) keep = (keep + 1) / 2;
        for (int j = floor; j < n && !shut; j++) {
            const float v = dsp::abs(numbers[j]);
            if (v > peak) peak = v;
            if (v < 1e-5f || (have == keep && v <= dsp::abs(best[have - 1].value))) continue;
            int p = have < keep ? have++ : have - 1;
            for (; p > 0 && dsp::abs(best[p - 1].value) < v; p--) best[p] = best[p - 1];
            best[p] = {uint16_t(j), 0, numbers[j]};
        }
        const float grain = d.keep > 0 ? peak / float(coarse ? coarse[i] : 2 + g.below(3)) + 1e-9f : 0;
        for (int j = 0; j < have; j++) {
            float v = best[j].value;
            if (grain > 0) {                            // round half to even, as the sketch does
                const float x = v / grain;
                float whole = float(int(x + (x < 0 ? -.5f : .5f)));
                if (dsp::abs(dsp::abs(x - float(int(x))) - .5f) < 1e-6f && (int(whole) & 1)) whole -= x < 0 ? -1.f : 1.f;
                v = whole * grain;
            }
            if (d.flip && g.unit() < .5f) v = -v;
            if (v == 0) continue;
            v *= lift;
            if (d.split > 0 && gone > .05f && have * 2 <= most) {
                const float half = .5f * d.split * gone, bin = float(best[j].bin) + .5f;
                const int down = int(bin * dsp::exp2(-half)), up = int(bin * dsp::exp2(half));
                grown[stored++] = {uint16_t(down), 0, v * .75f};
                if (up < n && up != down) grown[stored++] = {uint16_t(up), 0, v * .7f};
                continue;
            }
            const int bin = d.sag > 0 ? int((float(best[j].bin) + .5f) * dsp::exp2(-d.sag * gone)) : best[j].bin;
            grown[stored++] = {uint16_t(bin), 0, v};
        }
        // Where the next hold starts.
        int hold = 1;
        if (d.stick > 0) {
            const float s = speed(at), slow = s > .02f ? s : .02f;
            hold = int(d.stick * dsp::exp2(d.slip * dsp::log2(1 / slow)));
            hold = hold < 1 ? 1 : hold > 60 ? 60 : hold;
        }
        at += hold;
    }
    start_[made] = stored;
    numbers_ = new Number[uint32_t(stored) + 1];
    if (!numbers_) { delete[] grown; clear(); return false; }
    memcpy(numbers_, grown, uint32_t(stored) * sizeof(Number));
    delete[] grown;
    frames_ = count;
    stored_ = stored;
    take_apart();
    return true;
}

// Its strongest pitches in the first half second, to the ear, not too near each other.
void Copy::take_apart() {
    static float sum[Mdct::kMax];
    const int n = size_, look = 24000 / n < frames_ ? 24000 / n : frames_;
    memset(sum, 0, uint32_t(n) * 4);
    memset(strong, 0, sizeof strong);
    parts = 0;
    for (int f = 0; f < look; f++) {
        int c;
        const Number *x = numbers(f, &c);
        float e = 0;
        for (int i = 0; i < c; i++) { sum[x[i].bin] += x[i].value * x[i].value; e += x[i].value * x[i].value; }
        for (int at = f * n / 512; at < kStrong && at * 512 < (f + 1) * n; at++) if (e > strong[at]) strong[at] = e;
    }
    for (float &x : strong) x = dsp::sqrt(x);
    for (int b = 0; b < n; b++) if (sum[b] > 0) { const float w = ear((float(b) + .5f) * 24000 / float(n)); sum[b] = dsp::sqrt(sum[b]) * w; }
    int bin[kParts], found = 0;
    float loud[kParts], top = 0;
    while (found < kParts) {
        int best = -1;
        float most = 0;
        for (int b = 0; b < n; b++) {
            if (sum[b] <= most) continue;
            bool near = false;
            for (int k = 0; k < found; k++) { const int apart = b > bin[k] ? b - bin[k] : bin[k] - b; near = near || apart < 3 || float(apart) < .07f * float(b); }
            if (!near) { most = sum[b]; best = b; }
        }
        if (!found) top = most;
        if (best < 0 || most < top * .003f) break;
        int p = found++;
        for (; p > 0 && bin[p - 1] > best; p--) { bin[p] = bin[p - 1]; loud[p] = loud[p - 1]; }
        bin[p] = best; loud[p] = most;
    }
    if (!found) return;
    parts = kParts;
    for (int k = 0; k < kParts; k++) {
        const int i = k % found, round = k / found;
        const float up = 1.1f * top / loud[i];
        part[k] = {i ? int(dsp::sqrt(float(bin[i - 1] + 1) * float(bin[i] + 1))) : 0, i + 1 < found ? int(dsp::sqrt(float(bin[i] + 1) * float(bin[i + 1] + 1))) : n,
                   float(1 << (round > 3 ? 3 : round)), up < 1 ? 1 : up > 12 ? 12 : up};
    }
}

}  // namespace machines
