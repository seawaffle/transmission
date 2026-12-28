#include "link.hpp"

#include <enaga/string.h>

#include "four.hpp"

namespace machines {

using namespace enaga;

float Link::numbers_[Mdct::kMax], Link::wave_[2 * Mdct::kMax];

bool Link::init() {
    for (int i = 0; i < kSizes; i++) {
        if (!codecs_[i].init(128 << i)) return false;
        for (int j = 0; j < 128; j++) {
            ear_[i][j] = ear((float(j) + .5f) * 24000.0f / 128 + 20);
        }
    }
    for (int i = 0; i < Mdct::kMax; i++) octaves_[i] = dsp::log2(float(i) + .5f);
    past_ = new Past[kPast];
    if (!past_ || !space.init()) return false;
    for (float *&x : space_ring_) { x = new float[kRing]; if (!x) return false; memset(x, 0, kRing * 4); }
    for (Track &t : tracks_) {
        t.ring = new float[kRing];
        if (!t.ring) return false;
        memset(t.ring, 0, kRing * 4);
    }
    return true;
}

void Link::pan(int track, float p) {
    tracks_[track].left = dsp::cos_turns(p * .25f);
    tracks_[track].right = dsp::sin_turns(p * .25f);
}

// One frame's numbers as this strike has them, loudest first again.
int Link::feel(const Track &t, const Number *in, int count, float age, Number *out, float tuned) const {
    const Touch &h = t.touch;
    const int n = t.copy->size();
    const float hz = 24000.0f / float(n), up = hz / t.copy->base;
    const float ratio = tuned * h.tune * t.sway.tune * (1 + h.bend * dsp::exp(-age * 14)), hard = h.hard + t.sway.hard;
    float point = h.point + t.sway.point;
    point = point < 0 ? 0 : point > 1.5f ? 1.5f : point;
    const float gone = h.ring > 0 ? age * 1.4427f / h.ring : 0;                 // halvings at the lowest pitch
    const float first = dsp::log2(up);
    float octave[Copy::kLoudest + 3], power[Copy::kLoudest + 3], value[Copy::kLoudest + 3];    // room for a last four that isn't full
    int full = count;
    for (int i = 0; i < count; i++) {
        const float o = (float(in[i].bin) + .5f) * up > 1 ? octaves_[in[i].bin] + first : 0;
        // A hard mallet turns about a point two octaves up, so it is brighter without being much louder.
        const float tilt = hard > 0 ? hard * (o - 2.2f) : hard * o;
        octave[i] = o;
        power[i] = (tilt > 1.2f ? 1.2f : tilt) - gone * (1 + h.dull * o);
        value[i] = in[i].value;
    }
    for (; full & 3; full++) octave[full] = power[full] = value[full] = 0;
    for (int i = 0; i < full; i += 4) (Four::at(value + i) * exp2(Four::at(power + i))).to(value + i);
    if (point > 0) {
        const float reach = .5f * point;
        float over[Copy::kLoudest + 3];
        for (int i = 0; i < count; i++) over[i] = (float(in[i].bin) + .5f) * up;
        for (int i = count; i < full; i++) over[i] = 0;
        for (int i = 0; i < full; i += 4) (Four::at(value + i) * sin_turns((Four::at(over + i) - 1) * reach + .25f)).to(value + i);
    }
    if (h.beat > 0) {
        const float turned = .5f * h.beat * age;
        for (int i = 0; i < full; i += 4) (Four::at(value + i) * sin_turns((Four::at(octave + i) * .3f + 1) * turned + .25f)).to(value + i);
    }
    int made = 0;
    for (int i = 0; i < count; i++) {
        const int at = int((float(in[i].bin) + .5f) * ratio);
        if (at >= n) continue;
        const float v = value[i], loud = dsp::abs(v);
        int p = made++;
        for (; p > 0 && dsp::abs(out[p - 1].value) < loud; p--) out[p] = out[p - 1];
        out[p] = {uint16_t(at), 0, v};
    }
    return made;
}

int Link::suffer(const Track &t, Number *x, int count) const {
    const float hz = 24000.0f / float(t.copy->size());
    if (t.miss == kBreak && t.lost_count) {
        int made = 0;
        for (int i = 0; i < count; i++) {
            const float f = (float(x[i].bin) + .5f) * hz;
            bool gone = false;
            for (int k = 0; k < t.lost_count; k++) gone = gone || dsp::abs(f - t.lost[k]) < .03f * f + .6f * hz;
            if (!gone) x[made++] = x[i];
        }
        return made;
    }
    if (t.miss == kSteal && t.stolen > 0) move(x[0], t.stolen, t.copy->size());
    if (t.copy->borrows) for (int i = 0; i < count && i < kBorrowMost; i++) if (t.borrowed[i] > 0) move(x[i], t.borrowed[i], t.copy->size());
    return count;
}

// A low pitch would otherwise be too weak to get in.
void Link::move(Number &x, float hz, int size) const {
    const int bin = int(hz * float(size) / 24000);
    if (bin >= size) return;
    int s = 0;
    while (128 << s < size) s++;
    const float gain = ear_[s][x.bin >> s] / ear_[s][bin >> s];
    x.value *= gain > 4 ? 4 : gain < .5f ? .5f : gain;
    x.bin = uint16_t(bin);
}

// The link has confused two machines: the further one has fallen apart, the more of its pitches are really another's,
// and it keeps them until it is struck again. Needs somebody else sounding.
void Link::borrow(int track) {
    Track &t = tracks_[track];
    const float gone = t.copy->gone(within(t, t.frame));
    for (int i = 0; i < kBorrowMost - 2; i++) {         // the last two stay its own
        if (t.borrowed[i] > 0 || gone < .12f + .8f * float((i * 5 + 3) % kBorrowMost) / kBorrowMost) continue;
        const Track &o = tracks_[(track + 1 + chance_.below(kTracks - 1)) % kTracks];
        if (o.voice > 0 && trail_at_ - o.voiced < 48) t.borrowed[i] = o.voice;       // heard within half a second
    }
}

void Link::strike(int track, const Copy *copy, float level, const Touch &touch, const Trick &trick) {
    tracks_[track].next_trick = trick;
    tracks_[track].next_touch = touch;
    tracks_[track].next_level = level;
    tracks_[track].next = copy;
}

// LOSS: the last third of a second over and over, each time round a copy of the copy: fewer numbers, rounder, stickier,
// a little out of place. It costs less than playing.
void Link::remember() {
    Past &p = past_[past_at_ % kPast];
    p.jobs = p.pooled = 0;
    for (int i = 0; i < job_count_ && p.jobs < 48; i++) {
        Job j = jobs_[i];
        if (j.track >= kTracks) continue;
        if (p.pooled + j.count > 768) j.count = 768 - p.pooled;
        for (int k = 0; k < j.count; k++) p.pool[p.pooled + k] = pool_[j.from + k];
        j.from = p.pooled;
        p.pooled += j.count;
        j.at = (j.at - int(now_ & (kRing - 1))) & (kRing - 1);                  // from the slot's start
        p.job[p.jobs++] = j;
    }
    past_at_++;
}

void Link::lose() {
    const int pass = lost_ / loop_, place = lost_ % loop_, stick = 1 << (pass / 2 > 3 ? 3 : pass / 2);
    lost_++;
    const float left = dsp::exp2(-float(pass) * (.35f + .5f * pressure_[kLoss]));
    for (int i = 0; i < job_count_; i++) if (masks_[kLoss] >> jobs_[i].track & 1u) jobs_[i].count = 0;
    const Past &p = past_[(past_at_ - loop_ + (place & ~(stick - 1)) + 2 * kPast) % kPast];
    for (int i = 0; i < p.jobs && job_count_ < kJobs; i++) {
        Job j = p.job[i];
        if (!(masks_[kLoss] >> j.track & 1u) || (j.size > kSlot && int(now_ / kSlot) % (j.size / kSlot))) continue;
        int keep = int(float(j.count) * left + .999f);
        if (pass > 5 && chance_.unit() < .1f * float(pass - 5)) keep = 0;
        if (pooled_ + keep > kPool) break;
        const float grain = j.count ? dsp::abs(p.pool[j.from].value) / float(pass > 4 ? 1 : 6 - pass) : 1;
        const int first = pooled_;
        for (int k = 0; k < keep; k++) {
            Number x = p.pool[j.from + k];
            const float v = x.value / grain;
            x.value = float(int(v + (v < 0 ? -.5f : .5f))) * grain;
            const int slip = pass > 1 ? chance_.below(pass) - pass / 2 : 0, bin = int(x.bin) + slip;
            if (x.value != 0 && bin >= 0 && bin < j.size) pool_[pooled_++] = {uint16_t(bin), 0, x.value};
        }
        jobs_[job_count_++] = {j.track, j.size, (j.at + int(now_ & (kRing - 1))) & (kRing - 1), pooled_ - first, first};
    }
}

Link::Doing Link::doing(int track) const {
    const Track &t = tracks_[track];
    const Copy *c = t.copy;
    Doing d = {c ? t.trick.kind : int(kNoTrick), 0, t.turn, t.strikes};
    if (!c) return d;
    if (d.kind == kSpill) d.far = float(t.frame) / float(Copy::kParts * each(t));
    if (d.kind == kBloom) d.far = lands(t) ? float(t.frame) / float(lands(t)) : 1;
    if (d.kind == kHang) d.far = t.loose || t.frame < sticks(t) ? 0 : float((t.frame - sticks(t)) * c->size()) / kSlot;
    return d;
}

// Each pitch by itself, from its own moment. SPILL: from its strike. BLOOM: round the first 80 ms, all of them till it lands.
int Link::pieces(const Track &t, int frame, int most, Number *out) const {
    const Copy &c = *t.copy;
    const int n = c.size(), keep = stay(t), first = 3840 / n + 1 < c.frames() ? 3840 / n + 1 : c.frames();
    const bool gathers = !spills(t);
    const float x = gathers ? float(frame) / float(lands(t)) : 0;
    const int few = gathers ? (most > 24 ? 12 : 3) : most > 24 ? 24 : 8;
    Number some[24], felt[24];
    int made = 0;
    for (int k = 0; k < c.parts; k++) {
        float gain = c.part[k].lift;
        int f = frame % first;
        if (gathers) {
            const float in = float(keep) + x * float(Copy::kParts - keep) - float(k);
            if (in <= 0) break;
            gain *= (in < 1 ? in : 1) * (.45f + .35f * x);
        } else f = frame - (t.turn[k] < keep ? 0 : t.turn[k] - keep + 1) * each(t);
        if (f < 0 || f >= c.frames()) continue;
        int count, got = 0;
        const Number *in = c.numbers(f, &count);
        for (int i = 0; i < count && got < few; i++) if (in[i].bin >= c.part[k].from && in[i].bin < c.part[k].to) some[got++] = in[i];
        if (!got) continue;
        got = feel(t, some, got, gathers ? 0 : float(f * n) / 48000, felt, c.part[k].tuned);
        for (int i = 0; i < got && made < Copy::kLoudest; i++) {
            Number y = felt[i];
            y.value *= gain;
            const float loud = dsp::abs(y.value);
            int p = made++;
            for (; p > 0 && dsp::abs(out[p - 1].value) < loud; p--) out[p] = out[p - 1];
            out[p] = y;
        }
    }
    return made;
}

void Link::slot() {
    Offer offers[kTracks * 4 + 2];
    int count = 0;
    const int slots = int(now_ / kSlot);
    job_count_ = job_next_ = pooled_ = 0;
    int frames = 1;                                     // this slot's, so that they can share the work
    for (const Track &t : tracks_) if (const Copy *c = t.next ? t.next : t.copy) frames += c->size() < kSlot ? kSlot / c->size() : 1;
    const int fair = kFelt / frames;
    const bool flooded = masks_[kFlood] && masks_[kFlood] != kAll, starved = masks_[kStarve] && masks_[kStarve] != kAll;      // aimed
    // Pressure starts from nothing once a pad is held, so just holding it must already do most of it.
    const float flood = .75f + .25f * pressure_[kFlood], starve = .75f + .3f * pressure_[kStarve];
    for (int i = 0; i < kTracks; i++) {
        Track &t = tracks_[i];
        const bool frozen = (masks_[kFreeze] | masks_[kRewind]) >> i & 1u;
        if (t.next && t.copy && busy(t) && !t.next_trick.now) t.next = nullptr;      // a run is finished first
        if (t.next && !(frozen && t.copy) && (!t.copy || t.copy->size() <= kSlot || slots % (t.copy->size() / kSlot) == 0) &&
            (t.next->size() <= kSlot || slots % (t.next->size() / kSlot) == 0)) {
            t.copy = t.next; t.struck = t.next_level; t.touch = t.next_touch; t.next = nullptr; t.frame = 0;
            t.missed = t.owed = t.lost_count = 0;
            t.stolen = 0;
            for (float &b : t.borrowed) b = 0;
            t.trick = t.next_trick;
            t.loose = false;
            t.strikes++;
            for (int k = 0; k < Copy::kParts; k++) t.turn[k] = uint8_t(t.strikes % 3 == 0 ? k : t.strikes % 3 == 1 ? Copy::kParts - 1 - k : (k * 5 + int(t.strikes)) % Copy::kParts);      // up, down, scattered
            if (t.trick.kind == kHang) {
                const int end = 7 + int(t.trick.time * 5.9f) + 1;
                float struck = 0, there = 0;
                for (int k = 0; k < end && k < Copy::kStrong; k++) { float &most = k < 7 ? struck : there; if (t.copy->strong[k] > most) most = t.copy->strong[k]; }
                t.hung = there > 0 ? .7f * (struck > there ? struck : there) / there : 1;
                t.hung = (t.hung < .5f ? .5f : t.hung > 6 ? 6 : t.hung) * (.15f + .85f * t.trick.depth);
            }
        }
        if (!t.copy) { t.asked = false; t.got = 0; continue; }
        t.level = t.struck * t.sway.gain;
        const int n = t.copy->size();
        if (n > kSlot && slots % (n / kSlot)) continue;                         // in the middle of a long frame
        t.asked = false;
        t.got = 0;
        const int parts = n < kSlot ? kSlot / n : 1;
        const bool hangs = t.trick.kind == kHang, spilt = spills(t);
        const int all = t.copy->frames() + (spilt ? (Copy::kParts - stay(t)) * each(t) : lands(t));
        if (hangs && t.frame * n > 3360) t.level *= t.hung;
        if (t.copy->borrows) borrow(i);
        // Aimed, FLOOD makes the others stand back, also while the one it is aimed at is quiet, and STARVE turns its own away.
        const bool fed = flooded && (masks_[kFlood] >> i & 1u);
        if (flooded && !fed && chance_.unit() < .92f + .06f * pressure_[kFlood]) continue;
        if (starved && (masks_[kStarve] >> i & 1u) && chance_.unit() < starve) { t.kept_count = 0; continue; }
        for (int p = 0; p < parts; p++) {
            if (t.frame + p >= all && (!hangs || t.loose)) break;
            const bool apart = spilt || t.frame + p < lands(t);
            const int at = within(t, t.frame + p);
            int c = 0;
            const Number *x = apart ? nullptr : t.copy->numbers(at, &c);
            if (!c && !apart) continue;
            // Only the loudest few can win when there is little room, so only they are worked out.
            int look = rate_ > 64 ? Copy::kLoudest : n <= 128 ? 10 : n == 256 ? 14 : 24;
            if (flooded) look = fed ? Copy::kLoudest : 4;         // what slips past it is only the bare bones
            if (look > fair) look = fair;
            Number *felt = felt_ + count * Copy::kLoudest;
            const int age = hangs && !t.loose && at * n > 3360 ? 3360 : at * n;
            c = apart ? pieces(t, t.frame + p, look, felt) : feel(t, x, c < look ? c : look, float(age) / 48000, felt);
            if (c) c = suffer(t, felt, c);
            if (!c) continue;
            x = felt;
            t.asked = t.asked || dsp::abs(x[0].value) * t.level > .02f;
            // Once let in, a track is hard to push out for 43 ms: turns, not flicker.
            const float push = !t.trick.kind ? 1.0f : hangs ? 1.5f : 4.0f;       // or the pieces, one at a time, lose to whole sounds
            const float stay = t.fed > 0 && t.fed < 4 ? 3.0f : 1.0f;
            offers[count++] = {x, c, i, p, t.level * t.hunger * t.need * t.feed * stay * (fed ? 400 * flood : 1) * push, n};
        }
    }
    // SPACE competes like anybody, as hard as MIX says.
    for (int side = 0; side < 2; side++) {
        int c;
        const Number *x = space.wet(side, &c);
        if (c) offers[count++] = {x, c, kTracks + side, 0, space.push() * (flooded ? 1 - .97f * flood : 1), kSlot};
    }
    // The strongest first. Each offer is already sorted, loudest first, so only the heads compete.
    float rate = rate_;
    if (flooded) rate = rate_ * 4 + 40 + 200 * pressure_[kFlood];
    else if (masks_[kFlood]) rate = rate_ * 4 + 40 + 800 * pressure_[kFlood];
    if (masks_[kStarve] && !starved) rate = 1.6f - 1.2f * pressure_[kStarve];
    credit_ += rate;
    if (credit_ > 4 * rate + 1) credit_ = 4 * rate + 1;
    constexpr int kLeaves = 64;                         // a power of two, over the 34 offers there can be
    int taken[kTracks * 4 + 2], sizes[kTracks * 4 + 2], all = 0;
    for (int i = 0; i < count; i++) {
        int s = 0;
        while (128 << s < offers[i].size) s++;
        sizes[i] = s;
        taken[i] = 0;
        all += offers[i].count;
    }
    auto strength = [&](int i) {
        const Offer &o = offers[i];
        const Number &x = o.numbers[taken[i]];
        return dsp::abs(x.value) * o.weight * ear_[sizes[i]][x.bin >> sizes[i]];
    };
    int room = int(credit_), won = 0;
    if (room > kPool - 1024) room = kPool - 1024;
    if (room >= all) {                                  // nothing to choose: all that can be heard gets in
        for (int i = 0; i < count; i++) {
            while (taken[i] < offers[i].count && strength(i) > 1e-4f) taken[i]++;
            won += taken[i];
        }
    } else if (room > 0) {
        // A knockout: when a head changes only its own few matches are played again. Of two alike the earlier offer wins.
        float head[kLeaves];
        uint8_t best[2 * kLeaves];                      // 1 is the final; the leaves are the offers themselves
        int leaves = 2;
        while (leaves < count) leaves *= 2;
        for (int i = 0; i < leaves; i++) { head[i] = i < count && offers[i].count ? strength(i) : -1; best[leaves + i] = uint8_t(i); }
        auto play = [&](int k) { const int a = best[2 * k], b = best[2 * k + 1]; best[k] = uint8_t(head[b] > head[a] ? b : a); };
        for (int k = leaves - 1; k > 0; k--) play(k);
        while (won < room) {
            const int i = best[1];
            if (!(head[i] > 1e-4f)) break;
            won++;
            head[i] = ++taken[i] < offers[i].count ? strength(i) : -1;
            for (int k = (leaves + i) >> 1; k > 0; k >>= 1) play(k);
        }
    }
    credit_ -= float(won);                              // whole numbers: exact
    // What got in becomes work: rounded coarsely when there is little room.
    float steps = rate * 1.5f;
    steps = steps < 3 ? 3 : steps > 400 ? 400 : steps;
    for (int i = 0; i < count; i++) {
        const Offer &o = offers[i];
        if (o.track >= kTracks) {
            if (!taken[i]) continue;
            jobs_[job_count_++] = {o.track, kSlot, int((now_ + uint32_t(kSlot)) & (kRing - 1)), taken[i], pooled_};
            for (int k = 0; k < taken[i]; k++) pool_[pooled_++] = o.numbers[k];
            continue;
        }
        Track &t = tracks_[o.track];
        const int n = t.copy->size();
        Job &j = jobs_[job_count_];
        j = {o.track, n, int((now_ + uint32_t(kSlot) + uint32_t(o.part * n)) & (kRing - 1)), taken[i], pooled_};
        if (!taken[i]) continue;
        t.got += taken[i];
        t.voice = (float(o.numbers[0].bin) + .5f) * 24000.0f / float(n);
        t.voiced = trail_at_;
        const float grain = dsp::abs(o.numbers[0].value) * t.level / steps, inv = 1 / grain;
        for (int k = 0; k < taken[i]; k++) {
            const float x = o.numbers[k].value * t.level * inv;
            pool_[pooled_++] = {o.numbers[k].bin, 0, float(int(x + (x < 0 ? -.5f : .5f))) * grain};
        }
        t.kept_count = taken[i] < Copy::kLoudest ? taken[i] : Copy::kLoudest;
        t.kept_size = n;
        memcpy(t.kept, pool_ + j.from, uint32_t(t.kept_count) * sizeof(Number));
        t.fade = 1;
        job_count_++;
    }
    // Who took the most, and its strongest pitch: what STEAL comes back with.
    int winner = -1, most = 0;
    for (int i = 0; i < count; i++) if (offers[i].track < kTracks && taken[i] > most) { most = taken[i]; winner = i; }
    const float prize = winner < 0 ? 0 : (float(offers[winner].numbers[0].bin) + .5f) * 24000.0f / float(tracks_[offers[winner].track].copy->size());
    for (int i = 0; i < kTracks; i++) {
        Track &t = tracks_[i];
        if (!t.copy) continue;
        const int n = t.copy->size(), span = n < kSlot ? 1 : n / kSlot;
        if (slots % span) continue;
        t.fed = t.got ? t.fed + span : 0;
        if (t.fed >= 8) t.fed = 4;
        // Hunger, per 43 ms: 1.25 up while it asks and gets nothing, .72 down when fed.
        const float time = float(span) * .25f * (hunger_ / .6f);
        if (t.asked && !t.got) t.hunger *= dsp::exp2(.32f * time);
        else t.hunger *= dsp::exp2((t.got ? -.47f : -.15f) * float(span) * .25f);
        t.hunger = t.hunger > 14 ? 14 : t.hunger < 1 ? 1 : t.hunger;
        // Starved: its last frame hangs, fading.
        if (!t.got && t.hold > 0 && t.kept_count && t.fade > .02f && t.kept_size == n && job_count_ < kJobs && pooled_ + t.kept_count < kPool) {
            t.fade *= dsp::exp(-float(span * kSlot) / (48000.0f * t.hold));
            jobs_[job_count_++] = {i, n, int((now_ + uint32_t(kSlot)) & (kRing - 1)), t.kept_count, pooled_};
            for (int k = 0; k < t.kept_count; k++) pool_[pooled_++] = {t.kept[k].bin, 0, t.kept[k].value * t.fade};
        }
        if (masks_[kFreeze] >> i & 1u) continue;
        int on = n < kSlot ? kSlot / n : 1;
        const bool missed = t.asked && !t.got;
        if (missed) {
            t.missed += span;
            if (t.missed == span && t.miss == kBreak && t.lost_count < kLostMost)
                for (int k = 0; k < count; k++) if (offers[k].track == i) { t.lost[t.lost_count++] = (float(offers[k].numbers[0].bin) + .5f) * 24000.0f / float(n); break; }
            if (t.miss == kSteal && winner >= 0) t.stolen = prize;
        } else t.missed = 0;
        if (!(masks_[kRewind] >> i & 1u) && (t.miss == kWait || t.miss == kRush)) {
            if (missed && t.missed < kPatience) { t.owed += on; continue; }
            if (t.miss == kRush && t.got && t.owed) { const int extra = t.owed < 2 * on ? t.owed : 2 * on; t.owed -= extra; on += extra; }
        }
        const uint32_t moved = uint32_t(t.copy->pace(within(t, t.frame)) * float(on * n) * (65536.0f / 48000));
        t.spun = masks_[kRewind] >> i & 1u ? t.spun - moved : t.spun + moved;
        if (masks_[kRewind] >> i & 1u) {
            t.frame -= on;
            if (t.frame < 0) t.frame = (t.copy->frames() - 1) / (2 + int(4 * pressure_[kRewind]));
            continue;
        }
        t.frame += on;
        if (t.trick.kind == kHang) { if (!t.loose) continue; }
        if (t.frame >= t.copy->frames() + (spills(t) ? (Copy::kParts - stay(t)) * each(t) : lands(t))) t.copy = nullptr;
    }
    if (masks_[kLoss]) lose();
    else { lost_ = 0; remember(); }
    trail();
}

void Link::trail() {
    Column &c = trail_[trail_at_ & (kTrail - 1)];
    int n = 0;
    for (int i = 0; i < job_count_ && n < kMarks; i++) {
        const Job &j = jobs_[i];
        if (j.track >= kTracks) continue;
        const float hz = 24000.0f / float(j.size);
        for (int k = 0; k < j.count && k < 5 && n < kMarks; k++) {              // a job's numbers are loudest first
            const Number &x = pool_[j.from + k];
            const float loud = 15 + 1.7f * dsp::log2(dsp::abs(x.value) + 1e-6f), y = 12.8f * dsp::log2((float(x.bin) + .5f) * hz / 47);
            if (loud < 2) break;
            c.mark[n++] = {uint8_t(y < 0 ? 0 : y > 127 ? 127 : y), uint8_t(loud > 15 ? 15 : loud), uint8_t(j.track)};
        }
    }
    c.count = uint8_t(n);
    int total = 0, each[kTracks + 2] = {};
    for (int i = 0; i < job_count_; i++) { each[jobs_[i].track] += jobs_[i].count; total += jobs_[i].count; }
    for (int t = 0; t < kTracks; t++) c.share[t] = uint8_t(total ? (each[t] * 15 + total - 1) / total : 0);
    c.space = uint8_t(total ? ((each[kTracks] + each[kTracks + 1]) * 15 + total / 2) / total : 0);
    trail_at_ = trail_at_ + 1;
}

void Link::work() {
    if (job_next_ >= job_count_) return;
    const Job &j = jobs_[job_next_++];
    memset(numbers_, 0, uint32_t(j.size) * 4);
    for (int k = 0; k < j.count; k++) numbers_[pool_[j.from + k].bin] += pool_[j.from + k].value;
    int s = 0;
    while (128 << s < j.size) s++;
    codecs_[s].inverse(numbers_, wave_);
    float *ring = j.track < kTracks ? tracks_[j.track].ring : space_ring_[j.track - kTracks];
    const int n = 2 * j.size, first = kRing - j.at < n ? kRing - j.at : n;
    enaga_add(ring + j.at, wave_, first);
    if (first < n) enaga_add(ring, wave_ + first, n - first);
}

void Link::render(float *left, float *right) {
    const int phase = int(now_ % kSlot) / kBlock;
    if (phase == 0) slot();
    // The slot's transforms sound in the next, so they are shared out over its blocks: none with the choosing, and twice as many
    // in those where SPACE has nothing to do. Tenths done by the end of each block:
    static const uint8_t done[kSlot / kBlock] = {0, 1, 3, 4, 6, 7, 9, 10};
    const int due = (job_count_ * done[phase] + 9) / 10;
    while (job_next_ < due) work();
    const int at = int(now_ & (kRing - 1));
    if (space.on()) {                                   // it hears what got through, and speaks a slot later
        float mono[kBlock];
        enaga_clear(mono, kBlock);
        for (Track &t : tracks_) enaga_add(mono, t.ring + at, kBlock);
        space.hear(mono);
    }
    space.work(phase, codecs_[2], ear_[2], rate_ > 64);
    static const float across[2][2] = {{.95f, .3f}, {.3f, .95f}};
    for (int i = 0; i < 2; i++) {
        enaga_mix(left, space_ring_[i] + at, kBlock, across[i][0]);
        enaga_mix(right, space_ring_[i] + at, kBlock, across[i][1]);
        enaga_clear(space_ring_[i] + at, kBlock);
    }
    for (Track &t : tracks_) {
        enaga_mix(left, t.ring + at, kBlock, t.left);
        enaga_mix(right, t.ring + at, kBlock, t.right);
        enaga_clear(t.ring + at, kBlock);
    }
    now_ += kBlock;
}

}  // namespace machines
