#include "tape.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

#include <new>

namespace machines {

using namespace enaga;

bool Tape::init() {
    ring_ = new (std::nothrow) uint8_t[kRing * uint32_t(kFrame)];
    stream_ = new (std::nothrow) uint8_t[kStream];
    return ring_ && stream_;
}

void Tape::hear(const float *left, const float *right, int frames, bool playing, bool bar) {
    if (!ring_) return;
    if (forget_ && !recording()) { asleep_ = true; played_ = false; }
    forget_ = false;
    // As it is heard with MASTER where it starts, whatever it is at, through a limiter like the output's.
    constexpr float volume = 70 * .0092f;
    float peak = 0;
    for (int i = 0; i < frames; i++) {
        const float a = dsp::abs(left[i]), b = dsp::abs(right[i]);
        peak = a > peak ? a : peak;
        peak = b > peak ? b : peak;
    }
    peak *= volume;
    still_ = peak > 1e-4f || playing ? 0 : still_ + uint32_t(frames);
    // Silence isn't kept, or an hour of it would push out what was played before.
    if (still_ > 96000 && !recording()) { asleep_ = true; played_ = false; return; }
    if (asleep_ || (playing && !played_)) { since_ = at_; marked_ = 0; }        // something new begins
    asleep_ = false;
    played_ = playing;
    if (bar) { mark_[marked_ % kMarks] = at_; marked_ = marked_ + 1; }
    envelope_ = peak > envelope_ ? peak : envelope_ * .996f;
    const float want = volume * (envelope_ > .8f ? .8f / envelope_ : 1), step = (want - gain_) / float(frames);
    uint8_t *to = ring_ + (at_ & (kRing - 1)) * uint32_t(kFrame);       // a block never runs over the end: both are powers of two
    for (int i = 0; i < frames; i++) {
        gain_ += step;
        for (int c = 0; c < 2; c++) {
            const int32_t v = int32_t(dsp::soft_clip((c ? right : left)[i] * gain_) * 8388000.0f);
            to[0] = uint8_t(v); to[1] = uint8_t(v >> 8); to[2] = uint8_t(v >> 16);
            to += 3;
        }
    }
    at_ = at_ + uint32_t(frames);
}

// Where a recording asked for now begins: on the bar line eight whole bars back, or as far back as there are any.
uint32_t Tape::from(int tempo, int &bars) const {
    uint32_t at, first, since;
    int n;
    do {                                                // again, if the audio wrote a mark meanwhile
        const uint32_t count = marked_;
        at = at_;
        since = since_;
        n = count ? int(count) - 1 : 0;
        if (n > kBack) n = kBack;
        first = count ? mark_[(count - 1 - uint32_t(n)) % kMarks] : at;
        if (count == marked_) { if (!count) n = -1; break; }
    } while (true);
    const uint32_t longest = kRing - 48000 * 25;        // so much is left for a slow card
    bars = n;
    if (n >= 0 && at - first <= longest) return first;
    // No bars: it was played by hand. As long as eight would be.
    bars = 0;
    uint32_t span = uint32_t(kBack) * 4 * 60 * 48000 / uint32_t(tempo);
    if (span > longest) span = longest;
    return at - since < span ? since : at - span;
}

int32_t Tape::start(const char *name, int tempo) {
    if (busy()) return ENAGA_FILE_BUSY;
    if (!ring_) return ENAGA_FILE_TOO_BIG;
    files::Info info;
    if (strncmp(name_, name[0] ? name : "TAKE", strlen(name[0] ? name : "TAKE"))) number_ = 1;
    for (;; number_++) {                                // the first number that isn't taken: never over another
        if (number_ > 999) { number_ = 1; return ENAGA_FILE_EXISTS; }
        ui::Line(name[0] ? name : "TAKE").add(' ').number(number_, 2, '0').copy_to(name_, sizeof name_);
        path_.clear().add("/RECORD/").add(name_).add(".WAV");
        if (files::info(path_, info) != ENAGA_FILE_OK) break;
    }
    wav::Format format;
    format.bits = 24;
    const int32_t r = writer_.create(path_, format, stream_, kStream);
    if (r != ENAGA_FILE_OK) return r;
    start_ = done_ = from(tempo, back_);
    error_ = ENAGA_FILE_OK;
    ran_ = played_;
    state_ = kOn;
    system::set_busy(true);
    return r;
}

void Tape::finish() {
    if (state_ == kOn && played_) { seen_ = marked_; state_ = kLast; }
    else if (state_ == kOn || state_ == kTail) end(at_, 480);
}

// Hands frames over to the stream. False once it can take no more just now.
bool Tape::pump(uint32_t to) {
    for (int turns = 0; turns < 64 && done_ != to; turns++) {
        uint8_t piece[64 * kFrame];
        uint32_t n = to - done_ < 64 ? to - done_ : 64;
        const uint32_t place = done_ & (kRing - 1);
        if (n > kRing - place) n = kRing - place;
        const uint8_t *data = ring_ + place * uint32_t(kFrame);
        const bool in = done_ - start_ < uint32_t(kFadeIn), out = state_ == kEnding && end_ - done_ < fade_ + 64;
        if (in || out) {                                // its two ends are smoothed, or they would click
            for (uint32_t i = 0; i < n; i++) {
                const uint32_t a = done_ - start_ + i, b = end_ - done_ - i;
                float g = a < uint32_t(kFadeIn) ? float(a) / kFadeIn : 1;
                if (out && b < fade_) g *= float(b) / float(fade_);
                for (uint32_t k = 0; k < 2; k++) {
                    const uint8_t *s = data + i * kFrame + k * 3;
                    const int32_t v = int32_t(float(int32_t(uint32_t(s[0]) << 8 | uint32_t(s[1]) << 16 | uint32_t(s[2]) << 24) >> 8) * g);
                    uint8_t *d = piece + i * kFrame + k * 3;
                    d[0] = uint8_t(v); d[1] = uint8_t(v >> 8); d[2] = uint8_t(v >> 16);
                }
            }
            data = piece;
        }
        const uint32_t took = writer_.write_bytes(data, n * uint32_t(kFrame));
        done_ += took;
        if (took < n) return false;
    }
    return true;
}

void Tape::close() {
    const int32_t r = writer_.close();
    if (error_ == ENAGA_FILE_OK) error_ = r;
    state_ = kOff;
    system::set_busy(false);
}

Tape::News Tape::update() {
    if (state_ == kOff) return kNothing;
    const int32_t card = writer_.status().state;
    if (card < 0) { if (recording()) end(at_, 0); error_ = card; close(); return kFailed; }         // what reached it is kept
    if (at_ - done_ > kRing - 4800) { if (recording()) end(at_, 0); error_ = ENAGA_FILE_BUSY; close(); return kFailed; }      // the card stood still for half a minute
    const uint32_t at = at_;                            // before the marks are looked at: what is handed over never passes an end
    if (recording()) {
        const bool runs = played_;
        if (at - start_ > 0xF0000000u / uint32_t(kFrame)) end(at, 480);         // as long as a WAV can be: four hours
        else if (state_ == kTail) { if (runs || still_ > kQuiet || at - tail_ > kLongest) end(at, 480); }
        else if (state_ == kLast && marked_ != seen_) end(mark_[seen_ % kMarks], 96);      // on the bar line, so that it loops
        else if (ran_ && !runs) { tail_ = at; state_ = kTail; }                 // stopped: it rings out
        ran_ = runs;
    }
    // A little behind while it goes on, so that the end can still be smoothed.
    const uint32_t to = recording() ? at - uint32_t(kBehind) : end_;
    if (int32_t(to - done_) > 0) pump(to);
    // Enaga writes in pieces of 32 KiB and leaves the last, smaller one for close(): waiting for nothing would be for ever.
    if (state_ != kEnding || done_ != end_ || writer_.status().buffered > 32768) return kNothing;
    close();
    return error_ == ENAGA_FILE_OK ? kSaved : kFailed;
}

void Tape::stop() {
    if (state_ == kOff) return;
    if (recording()) end(at_, 480);
    while (done_ != end_ && pump(end_)) {}
    close();
}

}  // namespace machines
