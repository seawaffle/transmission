// Recording: it begins on the bar line eight whole bars before it was asked for, is what was heard to the last bit, ends on the
// next bar line, or once it has rung out after a stop, never goes over another file, and what is silent isn't kept.
#include <enaga/testing.hpp>

#include <cstring>

#include "../tape.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Tape tape;
    t.check("init", tape.init());
    t.check("no card", tape.start("NAPOM", 120) == ENAGA_FILE_NO_CARD && !tape.busy());
    insert_card();
    // What goes in counts its own frames, so any frame of a file says when it was heard.
    uint32_t heard = 0;
    Tape::News news = Tape::kNothing;
    auto code = [](uint32_t n, int c) { return float(int(n * 7919u % 20011u) - 10005) / 30000 * (c ? -1.0f : .7f); };
    auto hear = [&](int blocks, bool playing, int bar, bool loud = true) {          // bar: every so many blocks
        for (int b = 0; b < blocks; b++) {
            float l[64], r[64];
            for (int i = 0; i < 64; i++) { l[i] = loud ? code(heard + uint32_t(i), 0) : 0; r[i] = loud ? code(heard + uint32_t(i), 1) : 0; }
            tape.hear(l, r, 64, playing, bar && b % bar == 0);
            heard += 64;
            if (b % 8 == 0) if (const Tape::News n = tape.update()) news = n;
        }
    };
    auto drain = [&] { for (int i = 0; i < 20000 && tape.busy(); i++) news = tape.update(); return news; };
    // Asks for the end while it plays; the bar goes on for 37 blocks more.
    auto last = [&] { tape.finish(); hear(37, true, 0); const uint32_t line = heard; hear(20, true, 1000); return line; };
    auto load = [&](const char *path, std::vector<uint8_t> &all) {
        enaga::files::Info i;
        if (enaga::files::info(path, i) != ENAGA_FILE_OK) return false;
        all.resize(i.size);
        return enaga::files::read_all(path, all.data(), uint32_t(all.size())) == int32_t(all.size());
    };
    // Where a file's frames came from: every one has to be what went in there, at one level, but for the two ends.
    auto place = [&](const std::vector<uint8_t> &f, uint32_t from) {
        const float volume = 70 * .0092f;
        const uint32_t n = uint32_t(f.size() - 44) / 6;
        for (uint32_t i = 48; i + 480 < n; i++) for (int c = 0; c < 2; c++) {
            const uint8_t *p = f.data() + 44 + i * 6 + uint32_t(c) * 3;
            const int32_t v = int32_t(uint32_t(p[0]) << 8 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 24) >> 8;
            const float want = enaga::dsp::soft_clip(code(from + i, c) * volume);
            if (std::fabs(float(v) / 8388000.0f - want) > .002f) { std::printf("frame %u: %f, not %f\n", i, double(v) / 8388000.0, double(want)); return false; }
        }
        return true;
    };
    std::vector<uint8_t> f;
    const int bar = 1500;                               // blocks: two seconds
    hear(500, false, 0);
    const uint32_t began = heard;
    hear(bar * 20 + 700, true, bar);
    t.check("it starts", tape.start("NAPOM", 120) == ENAGA_FILE_OK && tape.bars() == 8 && tape.recording());
    const uint32_t from = began + uint32_t(bar) * 12 * 64;
    // The bars start anew here, so the count goes on by itself.
    hear(3000, true, 0);
    const uint32_t end = last();
    t.check("it is saved", drain() == Tape::kSaved && !tape.busy() && !std::strcmp(tape.name(), "NAPOM 01"));
    t.check("there", load("/RECORD/NAPOM 01.WAV", f));
    std::printf("%zu bytes, %u frames wanted\n", f.size(), end - from);
    t.check("from bar line to bar line", f.size() == 44 + size_t(end - from) * 6);
    t.check("exactly what was heard", place(f, from));
    bool quiet = true;
    for (int c = 0; c < 6; c++) quiet = quiet && f[44 + size_t(c)] == 0;
    t.check("no click at the start", quiet);

    t.check("another", tape.start("NAPOM", 120) == ENAGA_FILE_OK);
    t.check("only one at a time", tape.start("NAPOM", 120) == ENAGA_FILE_BUSY);
    hear(100, true, 0); last(); drain();
    t.check("goes beside it", !std::strcmp(tape.name(), "NAPOM 02"));

    // Two bars in: there are only two.
    hear(10, false, 0);
    const uint32_t anew = heard;
    hear(bar * 2 + 9, true, bar);
    t.check("as far back as there is", tape.start("", 120) == ENAGA_FILE_OK && tape.bars() == 2);
    hear(64, true, 0); const uint32_t stop = last(); drain();
    t.check("no name: TAKE", !std::strcmp(tape.name(), "TAKE 01") && load("/RECORD/TAKE 01.WAV", f) && f.size() == 44 + size_t(stop - anew) * 6 && place(f, anew));

    // Stopped, and a long silence: what was played is still there to be had.
    hear(10, false, 0);
    const uint32_t late = heard;
    hear(bar * 10, true, bar);
    hear(40000, false, 0, false);
    t.check("after stopping", tape.start("LATE", 120) == ENAGA_FILE_OK && tape.bars() == 8);
    hear(1000, false, 0, false); tape.finish(); drain();
    t.check("what was played, and not the minute of silence", load("/RECORD/LATE 01.WAV", f) && f.size() / 6 < size_t(bar * 9 + 1500 + 1000 + 10) * 64);
    const std::vector<uint8_t> head(f.begin(), f.begin() + 44 + ptrdiff_t(bar) * 64 * 6);
    t.check("from its bar line", place(head, late + uint32_t(bar) * 64));

    // By hand, with nothing playing: as long as eight bars would be.
    hear(20000, false, 0);
    tape.start("HAND", 120);
    const uint32_t hand = heard;
    tape.finish(); drain();
    t.check("by hand: sixteen seconds at 120", tape.bars() == 0 && load("/RECORD/HAND 01.WAV", f) && f.size() == 44 + 48000u * 16 * 6 && place(f, hand - 48000 * 16));

    // Longer than the ring: it goes round.
    hear(10, false, 0);
    const uint32_t round = heard;
    hear(1, true, 1);
    tape.start("LONG", 120);
    hear(int(Tape::kRing / 64) * 3 / 2, true, 0);
    const uint32_t over = last(); drain();
    t.check("longer than the ring", load("/RECORD/LONG 01.WAV", f) && f.size() == 44 + size_t(over - round) * 6 && place(f, round));
    // A card that stands still for twenty seconds, then one that fails.
    hear(10, false, 0);
    const uint32_t slow = heard;
    hear(1, true, 1);
    tape.start("SLOW", 120);
    starve_streams(true); hear(15000, true, 0); starve_streams(false);
    hear(100, true, 0); const uint32_t slowly = last(); drain();
    t.check("a card that stands still loses nothing", load("/RECORD/SLOW 01.WAV", f) && f.size() == 44 + size_t(slowly - slow) * 6 && place(f, slow));
    // Stopped while it records: it rings out, and that is the end of it.
    auto stopped = [&](const char *name, int bars) { hear(10, false, 0); hear(1, true, 1); tape.start(name, 120); hear(bars, true, 0); };
    news = Tape::kNothing;
    stopped("RING", 500);
    hear(900, false, 0);
    t.check("stopped: it goes on while it rings", tape.recording() && news == Tape::kNothing);
    hear(400, false, 0, false);
    t.check("and ends by itself", news == Tape::kSaved && !tape.busy() && load("/RECORD/RING 01.WAV", f));
    const double after = double(f.size() / 6) / 64 - 501 - 900;
    std::printf("%.0f blocks of silence at its end\n", after);
    t.check("a quarter of a second after the last of it", after > 150 && after < 220);
    news = Tape::kNothing; stopped("HOLD", 500); hear(12500, false, 0);
    t.check("one that never stops ringing: fifteen seconds", news == Tape::kSaved && !tape.busy() && load("/RECORD/HOLD 01.WAV", f) && f.size() / 6 / 64 > 501 + 11200 && f.size() / 6 / 64 < 501 + 11300);
    news = Tape::kNothing; stopped("PRESS", 500); hear(100, false, 0); tape.finish();
    t.check("pressed while it rings: at once", !tape.recording() && drain() == Tape::kSaved);
    news = Tape::kNothing; stopped("AGAIN", 500); hear(100, false, 0); hear(100, true, 0);
    t.check("played again while it rings: that isn't in it", news == Tape::kSaved && load("/RECORD/AGAIN 01.WAV", f) && f.size() / 6 / 64 >= 601 && f.size() / 6 / 64 < 612);
    news = Tape::kNothing; stopped("BOTH", 500); tape.finish(); hear(20, true, 0); hear(50, false, 0); hear(400, false, 0, false);
    t.check("asked to end, then stopped in that bar", news == Tape::kSaved && !tape.busy());
    tape.start("FULL", 120); hear(100, true, 0);
    fail_card(ENAGA_FILE_FULL);
    t.check("a full card: it says so and stops", drain() == Tape::kFailed && tape.error() == ENAGA_FILE_FULL && !tape.busy());
    fail_card(0);
    tape.start("GONE", 120);
    hear(64, true, 0);
    tape.stop();
    t.check("the app goes: it is closed whole", !tape.busy() && load("/RECORD/GONE 01.WAV", f) && f.size() > 44);
    return t.finish();
}
