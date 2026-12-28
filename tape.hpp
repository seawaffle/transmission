// Recording. The last minute or so of what is heard is always kept, so that a recording can begin eight bars before it was
// asked for, on a bar line. The audio only fills a ring in memory; the main context writes it to the card at its own pace,
// first catching up, then keeping up.
#pragma once

#include <enaga/files.hpp>
#include <enaga/ui.hpp>
#include <enaga/wav.hpp>

namespace machines {

class Tape {
public:
    static constexpr int kBack = 8, kFrame = 6;         // bars; bytes a frame: 24-bit stereo
    static constexpr uint32_t kRing = 1u << 22;         // frames: 87 s. Eight bars and the one begun are 54 s at the slowest
    bool init();

    // Audio context: 64 frames, before MASTER. bar: a bar begins in them.
    void hear(const float *left, const float *right, int frames, bool playing, bool bar);

    // Main context.
    void forget() { forget_ = true; }                   // what was heard so far isn't to be recorded
    int32_t start(const char *name, int tempo);         // ENAGA_FILE_OK or an error. name: "" for a set without one
    // Ends it: at the end of the bar while something plays, else here. It is on the card once update() has said so.
    void finish();
    enum News { kNothing, kSaved, kFailed };
    News update();                                      // every pass of the main loop
    void stop();                                        // the app goes: closes what there is
    bool recording() const { return state_ == kOn || state_ == kLast || state_ == kTail; }
    bool last() const { return state_ == kLast; }       // in its last bar
    bool busy() const { return state_ != kOff; }
    int bars() const { return back_; }                  // how many from before it was asked for
    int seconds() const { return int(((recording() ? at_ : end_) - start_) / 48000u); }
    uint32_t behind() const { return state_ == kOff ? 0 : (recording() ? at_ : end_) - done_; }     // frames the card has still to get
    const char *name() const { return name_; }          // the file's, without its ending
    int32_t error() const { return error_; }
private:
    static constexpr int kMarks = 16, kFadeIn = 48, kBehind = 512;
    static constexpr uint32_t kQuiet = 12000, kLongest = 48000 * 15;    // a tail is over after so much silence, or by then anyway
    static constexpr uint32_t kStream = 1u << 18;
    uint32_t from(int tempo, int &bars) const;
    bool pump(uint32_t to);
    void close();
    void end(uint32_t at, uint32_t fade) { end_ = at; fade_ = fade; state_ = kEnding; }
    uint8_t *ring_ = nullptr, *stream_ = nullptr;
    // Written by the audio.
    volatile uint32_t at_ = 0, since_ = 0, marked_ = 0; // frames heard; where this playing began; how many bar lines since
    volatile uint32_t mark_[kMarks] = {};
    volatile bool played_ = false, forget_ = false;
    bool asleep_ = true;
    volatile uint32_t still_ = 0;                                // frames of silence
    float envelope_ = 0, gain_ = 0;
    // The main context's.
    enum { kOff, kOn, kLast, kTail, kEnding };          // on; to the end of the bar; ringing out after a stop; to the card
    volatile int state_ = kOff;
    uint32_t start_ = 0, end_ = 0, done_ = 0;           // done: frames handed over so far, as a place
    uint32_t fade_ = 0, seen_ = 0, tail_ = 0;           // of its end, in frames; bar lines when it was asked to end; where playing stopped
    bool ran_ = false;                                  // something played at the last look
    int back_ = 0, number_ = 1;
    int32_t error_ = 0;
    enaga::ui::Line path_;
    char name_[24] = {};
    enaga::wav::Writer writer_;
};

}  // namespace machines
