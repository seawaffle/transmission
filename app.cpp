// The instrument on the SmplTrek's panel. The lower pads choose a track, the upper ones open its
// pages, everything global is on the F keys, F1 held changes what they do.
#include <enaga/app.hpp>
#include <enaga/string.h>
#include <enaga/dsp.hpp>
#include <enaga/ui.hpp>

#include "bench.hpp"
#include "clock.hpp"
#include "columns.hpp"
#include "crowd.hpp"
#include "disc.hpp"
#include "draw.hpp"
#include "files.hpp"
#include "kept.hpp"
#include "plate.hpp"
#include "poster.hpp"
#include "press.hpp"
#include "ribbon.hpp"
#include "roam.hpp"
#include "sheets.hpp"
#include "tape.hpp"
#include "wander.hpp"

extern "C" {                                            // read by tools/drive.py and soak.py
volatile uint32_t g_ready, g_blocks, g_phase_max[8], g_phase_sum[8], g_draw_max, g_draw_sum, g_draws;
volatile uint32_t g_drawn, g_turning;                    // portraits ready, and those ready from every side
volatile uint32_t g_spun[8];                             // how far each has turned, as link.spun() has it
volatile int32_t g_drift;                               // DRIFT, 0 to 100, for the tools
volatile uint32_t g_behind;                             // frames of a recording the card has still to get
volatile uint32_t g_lacking;                            // tracks whose other ways aren't all made yet
volatile uint32_t g_deal;                               // how long the last set dealt for a blank scene took
volatile uint32_t g_mark, g_kept;                        // differs when the set does; how often it was kept on the card
volatile uint32_t g_trick[8];                            // each track's TRICK
volatile int32_t g_making = -1;                          // the track being made, or -1
volatile int32_t g_bench = -1;                          // the case BENCH is at, or -1
volatile int32_t g_ratio;                               // SPACE's RATIO, -100 to 100, for the film
volatile int32_t g_rate = -1;                           // sets RATE when 0 or more
}

namespace {

using namespace machines;
using enaga::ui::Line;

enum Page { kMachine, kStrikePage, kPattern, kCopyPage, kNeedPage, kMod, kTrickPage, kTrackPages, kLinkPage = kTrackPages, kSpacePage, kProject, kDeal, kPerform, kMixer, kScenes, kVisual, kPages };
struct PageInfo { const char *name; int first, count; bool global; };
const PageInfo kInfo[kPages] = {
    {"MACHINE", kBody, 8, false}, {"STRIKE", kMallet, 8, false}, {"PATTERN", kSteps, 8, false}, {"COPY", kFrame, 4, false}, {"NEED", kNeed, 4, false},
    {"MOD", kShape, 8, false}, {"TRICK", kTrick, 4, false}, {"LINK", kRate, 3, true}, {"SPACE", kSize, 4, true}, {"PROJECT", kTempo, 4, true}, {"DEAL", kWide, 4, true},
    {"PERFORM", kRate, 2, true}, {"MIXER", 0, 0, true}, {"SCENES", kDrift, 2, true}, {"", kRate, 2, true}};
const char *const kEffectNames[kEffects] = {"LOSS", "FREEZE", "FLOOD", "STARVE", "DRAIN", "REWIND", "STALL"};

class Machines : public enaga::App, Files::Holder {
public:
    bool init() override {
        if (!player_.init() || !tape_.init()) return false;
        defaults(player_.state);
        dice_ = Rng(cycles() ^ enaga::ms() << 20);                              // a set of its own each time it starts
        if (!files_.start(dice_.next())) deal(player_.state, dice_);
        started_ = true;
        settle(at_scene_);
        roam_.start(dice_.next());
        enaga::system::frame_rate(30);
        return true;
    }

    void stop() override { bench_.stop(player_); tape_.stop(); files_.stop(); }   // the bench first: the set in hand is what is kept

    void update(uint32_t ms) override {
        now_ = ms;
        if (!bench_.running()) files_.update(ms, touched_ms_);
        if (const Tape::News news = tape_.update()) say(news == Tape::kSaved ? Line("SAVED: ").add(tape_.name()) : Line("REC: ").add(enaga::files::error_name(tape_.error())));
        g_behind = tape_.behind();
        g_mark = files_.mark();
        g_kept = files_.kept();
        g_drift = player_.state.global[kDrift];
        g_ratio = player_.state.global[kRatio];
        if (g_rate >= 0) { player_.state.global[kRate] = int16_t(g_rate); g_rate = -1; }
        player_.first(track_);
        bench_.update(player_, ms);
        if (bench_.ended()) tape_.forget();
        g_bench = bench_.running() ? bench_.which() : -1;
        player_.settled(!bench_.running() && ms - turned_ms_ > 350);
        player_.refresh();
        player_.turn();
        listen();
        player_.rate(bench_.running() ? bench_.rate() : roam_.at(player_.state.global[kRate], player_.playing(), ms));
        press_.follow(player_.link, rate_of(player_.rate()));
        columns_.follow(player_.link, rate_of(player_.rate()));
        bool all = true;
        for (int t = 0; t < 8; t++) all = all && player_.ready(t);
        g_ready = all;
        uint32_t lacking = 0;
        for (int t = 0; t < 8; t++) lacking += has_ways(player_.state.track[t]) && player_.ways(t) < kWays;
        g_lacking = lacking;
        g_making = player_.making();
        uint32_t drawn = 0, turning = 0;
        for (int t = 0; t < 8; t++) { drawn += player_.picture(t).ready(); turning += player_.picture(t).turns(); }
        g_drawn = drawn;
        for (int t = 0; t < 8; t++) { g_spun[t] = player_.link.spun(t); g_trick[t] = uint32_t(player_.state.track[t].v[kTrick]); }
        g_turning = turning;
        const uint32_t deals = wander_.deals(), from = cycles();
        if (bench_.running()) return;                   // the lights rest, and so do the travels
        if (const uint32_t arrived = wander_.update(player_, scenes_, stored_, dice_, ms)) {
            // CLR takes back what the hands did, not where the tracks have gone since.
            for (State &u : undo_) {
                for (int t = 0; t < 8; t++) if (arrived >> t & 1u) u.track[t] = player_.state.track[t];
                u.form = player_.state.form; u.plot = player_.state.plot; u.scale = player_.state.scale;
            }
            const int place = wander_.together();
            at_scene_ = place >= 0 && stored_ >> place & 1u ? place : -1;
        }
        if (wander_.deals() != deals) g_deal = cycles() - from;
        if (ms - lights_ms_ >= 33) { lights_ms_ = ms; lights(); }
    }

    // ------------------------------------------------------------------------------------------------ keys
    void on_key(int key, bool down) override {
        if (key == ENAGA_KEY_F1) { func_ = down; return; }
        if (!down) return;
        touched_ms_ = now_;
        if (bench_.shown()) { if (!bench_.running()) bench_.close(); else if (key == ENAGA_KEY_CLR) bench_.stop(player_); return; }
        dice_.state ^= enaga::ms() * 2654435761u | 1u;                          // when a hand moves is the best chance there is
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + 16) { scene(key - ENAGA_KEY_STEP1); return; }
        State &s = player_.state;
        if (key == ENAGA_KEY_F4 && func_) { record(); return; }
        if (files_.active() && files_.key(key)) return;
        switch (key) {
        case ENAGA_KEY_F2: open(func_ ? kVisual : kLinkPage); return;
        case ENAGA_KEY_F3: if (func_) files_.save(); else open(kProject); return;
        case ENAGA_KEY_F4: open(kDeal); return;
        case ENAGA_KEY_F5:
            if (func_) { player_.play(true); say("FROM THE TOP"); }
            else player_.play(!player_.playing());
            return;
        case ENAGA_KEY_F6: open(func_ ? kPerform : kSpacePage); return;
        case ENAGA_KEY_F7: open(kMixer); return;
        case ENAGA_KEY_F8: open(kScenes); return;
        case ENAGA_KEY_OK:
            if (page_ == kProject && !func_) { files_.open(); return; }
            if (func_) {
                int locked = 0;
                for (const TrackState &t : s.track) locked += t.locked;
                if (locked == 8) { say("ALL ARE LOCKED"); return; }
                remember();
                deal(s, dice_);
                at_scene_ = -1;
                settle(-1);
                say((locked ? Line().number(8 - locked).add(" DEALT: ") : Line("ALL EIGHT: ")).add(kFormNames[s.form]));
                return;
            }
            remember();
            if (pad_track_ >= 0) { say(Line("SIBLING: ").add(deal_near(s, track_, dice_))); touch(track_); }
            else { deal_track(s, track_, dice_); touch(track_); say(Line("TRACK ").number(track_ + 1).add(" DEALT")); }
            return;
        case ENAGA_KEY_CLR:
            if (func_) { remember(); roll_knobs(); if (page_ < kTrackPages) touch(track_); say("KNOBS ROLLED"); }
            else if (undos_) { undos_--; undo_at_ = (undo_at_ + kUndo - 1) % kUndo; swap(undo_[undo_at_]); wander_.keep(player_); say("UNDONE"); }
            else if (files_.undo()) say("BACK TO THE LAST ONE");
            else say("NOTHING TO UNDO");
            return;
        case ENAGA_KEY_LEFT: select(track_ + 7); return;
        case ENAGA_KEY_RIGHT: select(track_ + 1); return;
        case ENAGA_KEY_SELECT_LEFT: case ENAGA_KEY_SELECT_RIGHT:
            if (groups() > 1) group_ ^= 1;
            return;
        default: break;
        }
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) {
            Slot k;
            if (slot(key - ENAGA_KEY_PUSH_A, k)) { if (k.value == &player_.state.global[kRate]) stay(); *k.value = int16_t(k.param->initial); turned(key - ENAGA_KEY_PUSH_A, k); }
        }
    }

    void on_encoder(int encoder, int delta) override {
        touched_ms_ = now_;
        if (bench_.shown()) return;
        if (files_.active() && !(func_ && encoder == 4)) { if (encoder == 4) files_.turn(delta); return; }
        if (encoder == 4) {                             // VALUE: the track. With F1, RATE from anywhere
            if (func_ || page_ == kPerform || page_ == kVisual) {
                stay();
                int16_t &r = player_.state.global[kRate];
                r = int16_t(clamp(r + delta * 2, 0, 100));
                char b[8];
                kGlobalParams[kRate].format(r, b, sizeof b, nullptr);
                say(Line("RATE ").add(b).add(" KBPS"));
            } else select(track_ + (delta > 0 ? 1 : 7));
            return;
        }
        Slot k;
        if (!slot(encoder, k)) return;
        if (k.value == &player_.state.global[kRate]) stay();
        const int span = k.param->max - k.param->min;
        const int step = func_ && span >= 40 ? span / 20 : 1;
        // A quick turn goes further where there is far to go.
        const int fast = !func_ && span >= 60 && (delta > 1 || delta < -1) ? 3 : 1;
        *k.value = int16_t(clamp(*k.value + delta * step * fast, k.param->min, k.param->max));
        turned(encoder, k);
    }

    // ------------------------------------------------------------------------------------------------ pads
    // Fifteen in two staggered rows: the even numbers below, the odd above.
    void on_pad_press(int pad, int velocity) override {
        touched_ms_ = now_;
        if (bench_.shown()) { if (!bench_.running()) bench_.close(); return; }
        dice_.next();
        const bool performing = page_ == kPerform || page_ == kVisual;
        if (pad & 1) {
            const int n = pad / 2;
            if (performing) {
                player_.pressure[n] = 0;
                if (n == kDrain) drained_ms_ = now_;
                player_.held = player_.held | 1u << n;
                return;
            }
            if (func_) {
                const PageInfo &p = kInfo[n];
                if (!p.count) return;
                remember();
                deal_page(player_.state, track_, p.first, p.count, dice_);
                touch(track_);
                if (n == kMod && page_ == kMod) group_ = 0;                      // the first is always given, the second not
                say(Line(p.name).add(" DEALT"));
            } else open(Page(n));
            return;
        }
        const int t = pad / 2;
        TrackState &s = player_.state.track[t];
        if (func_ || page_ == kMixer) { s.mute = !s.mute; say(Line("TRACK ").number(t + 1).add(s.mute ? " MUTED" : " BACK")); return; }
        if (page_ == kDeal) { player_.state.lock(t, !s.locked); if (s.locked) wander_.halt(t, player_); say(Line("TRACK ").number(t + 1).add(s.locked ? " LOCKED" : " UNLOCKED")); return; }
        if (performing) {
            if (player_.held == 1u << kRepeat) { say("STALL TAKES ALL"); return; }
            if (player_.held) { player_.aimed = player_.aimed | 1u << t; aiming_ |= 1u << t; }     // aim the effect
            else player_.strike(t, .25f + .75f * float(velocity) / 127);
            track_ = t;
            return;
        }
        pad_track_ = t;
        select(t);
    }
    void on_pad_release(int pad) override {
        const int n = pad / 2;
        if (pad & 1) {
            player_.held = player_.held & ~(1u << n);
            if (!player_.held) { player_.aimed = 0; aiming_ = 0; }
            return;
        }
        if (pad_track_ == n) pad_track_ = -1;
        player_.lean[n] = 0;
        aiming_ &= ~(1u << n);
        player_.aimed = aiming_;
    }
    void on_pad_pressure(int pad, int pressure) override {
        const int n = pad / 2;
        if (pad & 1) { if (player_.held >> n & 1u) player_.pressure[n] = uint8_t(pressure); }
        else if (!bench_.shown() && (page_ == kPerform || page_ == kVisual)) player_.lean[n] = uint8_t(pressure);
    }

    // ------------------------------------------------------------------------------------------------ sound
    void audio(const float *, float *out, uint32_t frames) override {
        const uint32_t from = cycles();
        bench_.hear();
        float left[ENAGA_BLOCK_FRAMES] = {}, right[ENAGA_BLOCK_FRAMES] = {};
        const uint32_t bars = player_.bars();
        player_.audio(left, right);
        tape_.hear(left, right, int(frames), player_.playing(), player_.bars() != bars);
        // A limiter: the level follows peaks at once and lets go over a third of a second.
        const float volume = float(player_.state.global[kMaster]) * .0092f;
        float peak = 0;
        for (uint32_t i = 0; i < frames; i++) {
            const float a = enaga::dsp::abs(left[i]), b = enaga::dsp::abs(right[i]);
            peak = a > peak ? a : peak;
            peak = b > peak ? b : peak;
        }
        peak *= volume;
        envelope_ = peak > envelope_ ? peak : envelope_ * .996f;
        const float want = volume * (envelope_ > .8f ? .8f / envelope_ : 1), step = (want - gain_) / float(frames);
        for (uint32_t i = 0; i < frames; i++) {
            gain_ += step;
            out[2 * i] = enaga::dsp::soft_clip(left[i] * gain_);
            out[2 * i + 1] = enaga::dsp::soft_clip(right[i] * gain_);
        }
        const uint32_t took = cycles() - from, phase = g_blocks & 7;
        if (took > g_phase_max[phase]) g_phase_max[phase] = took;
        g_phase_sum[phase] = g_phase_sum[phase] + took / 16;
        g_blocks = g_blocks + 1;
    }

    // ------------------------------------------------------------------------------------------------ screens
    void draw(enaga::Canvas &c) override {
        const uint32_t from = cycles();
        const Page was = page_;
        const int looking = bench_.page();
        if (looking >= 0) page_ = Page(looking);
        if (bench_.shown() && looking < 0) bench_.draw(c);
        else if (files_.active()) files_.draw(c);
        else if (page_ == kVisual) {
            draw_stage(c, false);
            if (now_ - turned_ms_ < 1500 && turned_knob_ >= 0) { Knobs k; fill(k); draw_knobs(c, k, false); }
        } else if (page_ < kTrackPages) draw_track(c);
        else draw_global(c);
        if (tape_.recording()) {                        // how long it is so far, between the page's name and what is at its right
            const int s = tape_.seconds();
            Line t;
            if (s < 600) t.number(s / 60).add(':').number(s % 60, 2, '0'); else t.number(s / 60).add('M');
            const bool paper = page_ < kTrackPages && !files_.active();
            const int x = paper ? 44 : 38;
            c.rect(x, 2, tiny_width(t) + 4, 7, uint8_t(paper ? 0 : 15));
            tiny(c, x + 2, 3, t, paper ? 15 : 0);
        }
        if (now_ - said_ms_ < 1300 && said_[0]) {
            const int w = 6 * said_.length() + 5;
            c.rect(0, 88, w, 13, 15);
            c.text(3, 91, said_, 0);
        }
        page_ = was;
        const uint32_t took = cycles() - from;
        if (looking >= 0) bench_.drew(took);
        if (took > g_draw_max) g_draw_max = took;
        g_draw_sum = g_draw_sum + took / 16;
        g_draws = g_draws + 1;
    }

private:
    // One press begins a recording eight bars ago, the next ends it.
    void record() {
        if (tape_.recording()) { tape_.finish(); say(tape_.last() ? "REC TO END OF BAR" : "REC ENDED"); return; }
        if (tape_.busy()) { say("STILL SAVING"); return; }
        const int32_t r = tape_.start(files_.name(), player_.state.global[kTempo]);
        if (r != ENAGA_FILE_OK) say(Line("REC: ").add(enaga::files::error_name(r)));
        else if (tape_.bars()) say(Line("REC + LAST ").number(tape_.bars()).add(tape_.bars() == 1 ? " BAR" : " BARS"));
        else say("REC");
    }

    // ---- what the card keeps: the set and its scenes
    void give(Project &p) const override {
        p.now = player_.state;
        for (int i = 0; i < Project::kScenes; i++) p.scenes[i] = scenes_[i];
        p.stored = stored_;
        p.at_scene = at_scene_;
    }
    void take(const Project &p) override {
        const int16_t master = player_.state.global[kMaster];
        player_.state = p.now;
        if (started_) player_.state.global[kMaster] = master;                   // the volume is the hands'
        for (int i = 0; i < Project::kScenes; i++) scenes_[i] = p.scenes[i];
        stored_ = p.stored;
        at_scene_ = p.at_scene;
        undos_ = 0;
        settle(at_scene_);
    }
    void fresh() override {
        stored_ = 0;
        at_scene_ = -1;
        undos_ = 0;
        for (TrackState &t : player_.state.track) t.locked = false;
        deal(player_.state, dice_);
        settle(-1);
    }
    void bench() override {
        if (tape_.busy()) { bench_.refuse("RECORDING NOW"); return; }
        static const int pages[] = {kMachine, kStrikePage, kPattern, kCopyPage, kNeedPage, kMod, kTrickPage, kLinkPage, kSpacePage, kProject, kDeal, kPerform, kMixer, kScenes, kVisual};
        constexpr int count = int(sizeof pages / sizeof pages[0]);
        const char *names[count];
        for (int i = 0; i < count; i++) names[i] = pages[i] == kVisual ? "VISUAL" : kInfo[pages[i]].name;
        wander_.halt(player_);
        bench_.start(player_, pages, names, count);
    }
    void say(const char *text) override { said_.clear().add(text); said_ms_ = now_; }

    struct Slot { int16_t *value; const enaga::ui::Param *param; };
    static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
    int groups() const { return page_ == kMixer ? 2 : (kInfo[page_].count + 3) / 4; }

    // What knob i drives on this page.
    bool slot(int i, Slot &k) {
        if (i < 0 || i > 3) return false;
        State &s = player_.state;
        if (page_ == kMixer) { k = {&s.track[group_ * 4 + i].v[kLevel], &kTrackParams[kLevel]}; return true; }
        const PageInfo &p = kInfo[page_];
        const int n = group_ * 4 + i;
        if (n >= p.count) return false;
        if (p.global) k = {&s.global[p.first + n], &kGlobalParams[p.first + n]};
        else k = {&s.track[track_].v[p.first + n], &kTrackParams[p.first + n]};
        return true;
    }
    void turned(int knob, const Slot &k) {
        turned_knob_ = knob;
        turned_ms_ = now_;
        if (page_ == kMixer) touch(group_ * 4 + knob); else if (page_ < kTrackPages) touch(track_);
        int16_t *v = player_.state.track[track_].v;
        if (k.value == &v[kSteps] || k.value == &v[kHits]) { if (v[kHits] > v[kSteps]) { if (k.value == &v[kHits]) v[kHits] = v[kSteps]; else v[kHits] = v[kSteps]; } }
    }
    void roll_knobs() {
        for (int i = 0; i < 4; i++) { Slot k; if (slot(i, k)) *k.value = int16_t(k.param->min + dice_.below(k.param->max - k.param->min + 1)); }
        int16_t *v = player_.state.track[track_].v;
        if (v[kHits] > v[kSteps]) v[kHits] = v[kSteps];
    }

    void open(Page p) {
        files_.close();
        if (p == page_ && groups() > 1 && p < kTrackPages) { group_ ^= 1; return; }          // again: the other four
        page_ = p;
        group_ = 0;
        turned_knob_ = -1;
        if (p != kPerform && p != kVisual) { player_.held = 0; player_.aimed = 0; aiming_ = 0; for (uint8_t &x : player_.lean) x = 0; }
    }
    void touch(int t) { wander_.touch(t, player_, now_); }
    void settle(int place) { wander_.settle(place, player_, stored_, dice_); }
    void select(int t) { track_ = t % 8; player_.first(track_); }
    // A scene, or a step back. What is locked stays locked, whatever track is there now: that is the hands'.
    void swap(State s) {
        for (int t = 0; t < 8; t++) { const bool now = player_.state.track[t].locked; if (s.track[t].locked != now) s.lock(t, now); }
        player_.state = s;
    }
    void remember() { undo_[undo_at_] = player_.state; undo_at_ = (undo_at_ + 1) % kUndo; if (undos_ < kUndo) undos_++; }
    void scene(int n) {
        if (func_) { scenes_[n] = player_.state; stored_ |= 1u << n; at_scene_ = n; settle(n); say(Line("SCENE ").number(n + 1).add(" STORED")); return; }
        if (!(stored_ >> n & 1u)) { say(Line("SCENE ").number(n + 1).add(" IS EMPTY")); return; }
        remember();
        // RATE, HUNGER, the volume and the dice are the hands', not the scene's.
        State s = scenes_[n];
        for (int g : kept_) s.global[g] = player_.state.global[g];
        swap(s);
        at_scene_ = n;
        settle(n);
        say(Line("SCENE ").number(n + 1));
    }

    // RATE as it is now. stay: a hand is about to move it, from there.
    int rate_now() const { return int(player_.rate() + .5f); }
    void stay() { player_.state.global[kRate] = int16_t(rate_now()); roam_.touched(); }

    void fill(Knobs &k) {
        for (int i = 0; i < 4; i++) {
            Slot s;
            if (!slot(i, s)) continue;
            const enaga::ui::Param &p = *s.param;
            const int v = s.value == &player_.state.global[kRate] ? rate_now() : *s.value;
            k.name[i] = p.name;
            if (p.labels) Line(p.labels[v - p.min]).copy_to(k.value[i], 7);
            else if (p.format) p.format(v, k.value[i], 7, nullptr);
            else Line().number(v).add(p.unit ? p.unit : "").copy_to(k.value[i], 6);
            k.part[i] = float(v - p.min) / float(p.max - p.min);
        }
        if (page_ == kMixer) for (int i = 0; i < 4; i++) { static const char *const n[] = {"1", "2", "3", "4", "5", "6", "7", "8"}; k.name[i] = n[group_ * 4 + i]; }
        k.hot = now_ - turned_ms_ < 900 ? turned_knob_ : -1;
    }

    // ---- what the pictures follow
    // The log, a line a strike as it lands; how well each track is fed, smoothed; who the big picture is of.
    void listen() {
        for (int t = 0; t < 8; t++) {
            const Player::Struck &k = player_.struck[t];
            if (k.count != heard_[t]) {
                heard_[t] = k.count;
                const TrackState &s = player_.state.track[t];
                log_[log_at_++ % kLog].clear().number(t + 1).add(' ').add(kTrackParams[kBody].labels[s.v[kBody]]).add(" .").number(int(k.level * 99), 2).add(' ').number(int(k.hz + .5f));
            }
        }
        if (now_ - fed_ms_ < 30) return;
        fed_ms_ = now_;
        int most = 0;
        for (int t = 0; t < 8; t++) {
            const int got = player_.link.got(t);
            const float want = !player_.playing() && !got ? 1 : got ? float(got) / float(got + 3) * 1.15f : player_.link.asking(t) ? .05f : .8f;
            fed_[t] += (want - fed_[t]) * (want > fed_[t] ? .45f : .16f);
            recent_[t] += (float(got) - recent_[t]) * .12f;
            if (recent_[t] > recent_[most]) most = t;
        }
        if (most != star_ && now_ - star_ms_ > 700 && recent_[most] > 1.5f * recent_[star_] && !(player_.held >> kFreeze & 1u)) { star_ = most; star_ms_ = now_; }
    }
    // Data for a picture: a dozen numbers to all of them, as its sound is starved or fed.
    int data_for(int t) const { const float x = fed_[t] > 1 ? 1 : fed_[t] < 0 ? 0 : fed_[t]; return int(14 * enaga::dsp::exp2(x * 6.05f)); }

    // A machine inked over the canvas, dark on light or light on dark.
    void ink(enaga::Canvas &c, int t, int keep, int slip, int x, int y, int w, int h, bool paper) {
        const Picture &p = player_.picture(t);
        if (!p.ready()) return;
        p.draw(player_.view(t), keep, scratch_, slip);
        uint8_t *to = c.data();
        for (int j = 0; j < h; j++) {
            if (y + j < 0 || y + j > 127) continue;
            const uint8_t *from = scratch_ + j * Picture::kH / h * Picture::kW;
            uint8_t *line = to + (y + j) * 128;
            for (int i = 0; i < w; i++) {
                const int k = x + i, a = from[i * Picture::kW / w] / 17;
                if (k < 0 || k > 127 || a < 2) continue;
                line[k] = uint8_t(paper ? line[k] * (15 - a) / 15 : line[k] + (15 - line[k]) * a / 15);
            }
        }
    }

    void draw_track(enaga::Canvas &c) {
        const TrackState &s = player_.state.track[track_];
        const PageInfo &p = kInfo[page_];
        c.clear(13);
        const Picture &picture = player_.picture(track_);
        if (page_ == kPattern) {
            draw_cycle(c, player_, 80, 57, track_);
            for (int t = 0; t < 8; t++) {               // hits of steps, a line a track
                const int16_t *v = player_.state.track[t].v;
                const int y = 24 + t * 9;
                if (t == track_) c.rect(1, y - 2, 28, 9, 0);
                tiny(c, 3, y, Line().number(t + 1), t == track_ ? 15 : 7);
                tiny(c, 10, y, player_.state.track[t].mute ? "OFF" : Line().number(v[kHits]).add('/').number(v[kSteps]), t == track_ ? 15 : 7);
            }
        } else if (page_ == kCopyPage) {
            kept_page_.draw(c, player_.sound(track_), player_.outline(track_), player_.link.place(track_));
        } else if (page_ == kNeedPage) {
            press_.draw(c, track_);
        } else if (page_ == kMod) {
            ribbon_.draw(c, player_.state, player_.mods(), track_, group_);
        } else if (page_ == kTrickPage) {
            disc_.draw(c, player_.link, track_, s, now_);
        } else {
            // The plate: axes and marks, the machine over them, and its real pitches down the side.
            dashes(c, 0, 57, 127, 57, 9);
            dashes(c, 84, 8, 84, 103, 9);
            ink(c, track_, player_.playing() || player_.link.place(track_) >= 0 ? data_for(track_) : 900, 0, 0, 8, 128, 96, true);
            cross(c, 122, 22, 0);
            cross(c, 122, 97, 0);
            if (!picture.ready()) tiny(c, 58, 54, "DRAWING", 5);
            pitches(c, s);
            if (page_ == kMachine) tiny(c, 2, 97, kWorksNames[s.works], 6);
        }
        over_text(c, 2, 2, Line().number(track_ + 1), 3);
        over_text(c, 15, 2, p.name, 1);
        over(c, 15, 10, kTrackParams[kBody].labels[s.v[kBody]], false, 4, 11);
        if (s.mute) over(c, 40, 10, "MUTED");
        if (player_.making() == track_) over(c, 40, 10, "MAKING");
        if (groups() > 1) for (int i = 0; i < 2; i++) c.rect(120 + 4 * i, 3, 3, 3, uint8_t(i == group_ ? 0 : 10));
        // Its share of the link just now.
        const int got = player_.link.got(track_), w = got * 36 / (got + 6);
        c.rect(88, 11, 36, 1, 8);
        c.rect(88, 10, w, 3, 0);
        Knobs k;
        fill(k);
        draw_knobs(c, k, true);
    }

    // MACHINE: the pitches it is made of, in Hz. STRIKE: its last strikes, and where PLACE hits it.
    void pitches(enaga::Canvas &c, const TrackState &s) {
        if (page_ == kMachine) {
            static Cast cast_now;
            const Plan p = plan(s);
            cast(p.recipe, s.seed, cast_now);
            const float up = pitch_hz(s.v[kPitch]) / p.recipe.pitch;
            c.rect(0, 22, 1, 70, 3);        // clear of the word at the foot
            for (int i = 0; i < cast_now.pitches && i < 10; i++) {
                const int y = 23 + i * 7, hz = int(p.recipe.pitch * cast_now.ratio[i] * up + .5f);
                if (hz > 12000) break;
                c.rect(0, y + 5, 3 + int(cast_now.level[i] * 24), 1, 4);
                over(c, 3, y - 1, Line().number(hz), false, 1, 14);
            }
        } else if (page_ == kStrikePage) {
            int y = 98, shown = 0;
            for (uint32_t i = 0; i < kLog && i < log_at_ && shown < 9; i++) {
                const Line &l = log_[(log_at_ - 1 - i) % kLog];
                if (l.text()[0] != char('1' + track_)) continue;
                over(c, 2, y - shown * 7, l.text() + 2, false, shown ? 4 : 0, shown ? 11 : 15);
                shown++;
            }
            const int x = 84 + s.v[kPlace] * 36 / 100;
            c.rect(x, 16, 1, 34, 0);
            for (int i = 0; i < 4; i++) c.rect(x - i, 50 - i, 2 * i + 1, 1, 0);
        }
    }

    // PERFORM and the visualizer: whoever has the link, as it comes through. The held effects act on the picture too.
    void draw_stage(enaga::Canvas &c, bool panel) {
        const uint32_t held = player_.held;
        const int bottom = panel ? 102 : 128, passes = player_.link.passes();
        int who = star_;
        const uint32_t aimed = player_.aimed;
        if (held >> kFlood & 1u && aimed && !(aimed >> who & 1u)) for (who = 0; !(aimed >> who & 1u); who++) { }      // whose link it is now
        const bool paper = held >> kFlood & 1u;
        c.clear(paper ? 13 : 0);
        int keep = data_for(who);
        if (passes) { keep = 500 >> passes; if (keep < 9) keep = 9; }
        if (held >> kFlood & 1u) keep = 900;
        const int jump = held >> kRewind & 1u ? int(player_.link.slots() % 24) * 3 - 36 : 0;
        ink(c, who, keep, passes ? passes * 3 : 0, jump, panel ? 2 : 6, 128, panel ? 98 : 112, paper);
        draw_trail(c, player_.link, panel ? 72 : 92, panel ? 29 : 35, player_.aimed ? player_.aimed : 255u, paper);
        if (held >> kDrain & 1u) {                      // it runs out from the top, in strands
            Rng strand(7);
            const int gone = int(now_ - drained_ms_) * bottom / 2400;
            for (int x = 0; x < 128;) { const int w = 2 + strand.below(7), down = gone * (60 + strand.below(80)) / 100; c.rect(x, 0, w, down < bottom ? down : bottom, paper ? 13 : 0); x += w; }
        }
        if (held >> kRepeat & 1u) {                      // the middle of it, side by side, as often as it repeats
            int w = 64 >> (player_.pressure[kRepeat] >> 4);
            if (w < 2) w = 2;
            for (int y = 0; y < bottom; y++) { uint8_t some[64], *row = c.data() + y * 128; memcpy(some, row + 64 - w / 2, uint32_t(w)); for (int x = 0; x < 128; x++) row[x] = some[x & (w - 1)]; }
        }
        // What was just struck, up the side; and who this is.
        for (uint32_t i = 0; i < 3 && i < log_at_; i++) over(c, 121 - int(i) * 8, panel ? 70 : 88, log_[(log_at_ - 1 - i) % kLog], true, 0, i ? 9 : 15);
        over_text(c, 2, panel ? 14 : 3, Line().number(who + 1), 4);
        if (passes) over_text(c, 20, panel ? 14 : 3, Line("COPY ").number(passes), 2);
    }

    void draw_global(enaga::Canvas &c) {
        const State &s = player_.state;
        c.clear(0);
        if (page_ == kPerform) draw_stage(c, true);
        over_text(c, 2, 3, kInfo[page_].name, 1);
        char b[8];
        kGlobalParams[kRate].format(rate_now(), b, sizeof b, nullptr);
        Line rate(b);
        rate.add(" KBPS");
        if (page_ == kDeal) rate.clear().add(kFormNames[player_.state.form]);
        if (page_ == kScenes) rate.clear().add("F1 + STEP: STORE");
        if (page_ == kProject) rate.clear().add(files_.name()[0] ? files_.name() : "NOT SAVED").add(files_.name()[0] && files_.changed() ? " +" : "");
        over(c, 126 - tiny_width(rate), 3, rate, false, 3, 10);
        if (page_ == kMixer) {
            Columns::One tracks[8];
            for (int t = 0; t < 8; t++) tracks[t] = {s.track[t].v[kLevel], s.track[t].mute != 0, player_.struck[t].count, player_.struck[t].level};
            columns_.draw(c, tracks, group_, track_);
        } else if (page_ == kScenes) {
            Crowd::One tracks[8];
            for (int t = 0; t < 8; t++) {               // with DRIFT off they are all in the scene last recalled or stored, if any
                const bool drifts = s.global[kDrift] > 0;
                const Player::Struck &k = player_.struck[t];
                tracks[t] = {drifts ? wander_.at(t) : at_scene_, drifts ? wander_.going(t) : -1, s.track[t].mute || (drifts && (s.track[t].locked || wander_.held(t, now_))), k.count, k.level};
            }
            crowd_.draw(c, tracks, stored_, now_);
        } else {
            if (page_ == kPerform) {
                c.rect(0, 102, 128, 26, 0);
                c.rect(0, 102, 128, 1, 5);
                for (int e = 0; e < kEffects; e++) {
                    const int x = 2 + e % 4 * 32, y = 105 + e / 4 * 12;
                    const bool on = player_.held >> e & 1u;
                    if (on) { c.rect(x - 1, y - 1, 30, 10, 5); c.rect(x - 1, y - 1, 6 + player_.pressure[e] * 24 / 127, 10, 15); }
                    over(c, x + 1, y + 1, kEffectNames[e], false, 0, on ? 15 : 8);
                }
                return;
            }
            if (page_ == kLinkPage) {
                // All eight, each drawn with the data its sound is getting. Two are redrawn a frame: enough to follow.
                for (int n = 0; n < 2; n++) {
                    const int t = next_small_++ % 8;
                    const Picture &p = player_.picture(t);
                    if (!p.ready()) continue;
                    p.draw(player_.view(t), data_for(t) * 2 / 3, scratch_);
                    for (int j = 0; j < 30; j++) for (int i = 0; i < 31; i++) {
                        const uint8_t *a = scratch_ + (j * 96 / 30) * 128 + i * 4;
                        small_[t][j * 31 + i] = uint8_t((a[0] + a[2] + a[129] + a[131]) / 68);
                    }
                }
                for (int t = 0; t < 8; t++) {
                    const int x = t % 4 * 32, y = 12 + t / 4 * 45, got = player_.link.got(t), w = got * 20 / (got + 4);
                    const bool mute = s.track[t].mute;
                    if (player_.picture(t).ready()) for (int j = 0; j < 30; j++) for (int i = 0; i < 31; i++) {
                        const int g = small_[t][j * 31 + i];
                        if (g) c.pixel(x + i, y + j, uint8_t(mute ? g / 5 : got ? g : g * 9 / 15));
                    }
                    tiny(c, x + 2, y + 34, Line().number(t + 1), t == track_ ? 15 : got ? 11 : 6);
                    c.rect(x + 8, y + 35, 20, 3, 2);
                    c.rect(x + 8, y + 35, w, 3, uint8_t(got ? 15 : 2));
                }
                for (int i = 1; i < 4; i++) c.rect(32 * i - 1, 12, 1, 88, 2);
            } else if (page_ == kSpacePage) {
                sheets_.draw(c, player_.link, float(s.global[kDecay]) * .01f, float(s.global[kSpaceMix]) * .01f);
            } else if (page_ == kDeal) {
                Poster::Band bands[8];
                for (int t = 0; t < 8; t++) {           // each track's band is of the set it is from
                    const int place = wander_.at(t);
                    const State &from = place == wander_.most() ? s : stored_ >> place & 1u ? scenes_[place] : wander_.set(place);
                    const Player::Struck &k = player_.struck[t];
                    bands[t] = {s.track[t].locked ? s.track[t].form : from.form, s.track[t].locked ? s.track[t].plot : from.plot, s.track[t].mute, k.count, k.level, s.track[t].locked, uint32_t(s.track[t].seed) << 16 | s.track[t].tune};
                }
                poster_.draw(c, bands);
            } else if (page_ == kProject) {
                plate_.draw(c, files_.name(), files_.changed(), s.global[kSwing], player_.playing() ? player_.tick() : -1);
                tiny(c, 2, 95, "OK: FILES   F1 + F3: SAVE", 7);
            }
        }
        Knobs k;
        fill(k);
        draw_knobs(c, k, false);
    }

    void lights() {
        const bool performing = page_ == kPerform || page_ == kVisual;
        for (int t = 0; t < 8; t++) {
            const int got = player_.link.got(t), lit = got ? 3 + (got > 7 ? 7 : got) : 0;
            const bool mute = player_.state.track[t].mute, mine = t == track_ && !performing;
            if (page_ == kDeal && !performing) { const bool on = player_.state.track[t].locked; light(2 * t, on ? 10 : lit / 3, on ? 10 : lit / 4, on ? 10 : 0); }       // white: locked
            else if (mute) light(2 * t, mine ? 3 : 1, 0, 0);
            else if (mine) light(2 * t, 10, 4 + lit / 2, lit / 2);
            else light(2 * t, lit, lit > 6 ? lit - 4 : lit / 4, lit > 8 ? 4 : 1);
        }
        for (int i = 0; i < 7; i++) {
            if (performing) { const bool on = player_.held >> i & 1u; light(2 * i + 1, on ? 10 : 1, on ? 10 : 1, on ? 10 : 3); }
            else if (i == page_) light(2 * i + 1, 10, 5, 1);
            else light(2 * i + 1, 1, 1, 1);
        }
        for (int i = 0; i < 16; i++) {                  // drifting: as red as there are tracks there
            int red = i == at_scene_ ? 8 : 0;
            if (player_.state.global[kDrift]) { red = 0; for (int t = 0; t < 8; t++) red += wander_.at(t) == i; }
            enaga::step_led(i + 1, red, stored_ >> i & 1u ? (i == at_scene_ ? 5 : 3) : 0);
        }
        enaga::button_led(ENAGA_KEY_F5, 0, player_.playing() ? 8 : 0);
        enaga::button_led(ENAGA_KEY_F4, tape_.recording() ? 12 : 0, 0);
    }
    void light(int pad, int r, int g, int b) {
        const uint32_t x = uint32_t(r << 16 | g << 8 | b) + 1;
        if (lit_[pad] == x) return;
        lit_[pad] = x;
        enaga::pad_led(pad, unsigned(r), unsigned(g), unsigned(b));
    }

    static constexpr int kUndo = 8, kLog = 24;
    Line log_[kLog];
    uint32_t log_at_ = 0, heard_[8] = {}, fed_ms_ = 0, star_ms_ = 0;
    float fed_[8] = {}, recent_[8] = {};
    int star_ = 0, next_small_ = 0;
    uint8_t scratch_[Picture::kW * Picture::kH], small_[8][31 * 30];
    static constexpr int kept_[] = {kRate, kHunger, kMaster, kWide, kBusy, kNear, kLeave, kKin, kSize, kRatio, kDecay, kSpaceMix, kDrift, kStray};
    Player player_;
    Tape tape_;
    Wander wander_;
    Rng dice_{20};
    Sheets sheets_;
    Press press_;
    Disc disc_;
    Poster poster_;
    Crowd crowd_;
    Columns columns_;
    Plate plate_;
    Kept kept_page_;
    Page page_ = kMachine;
    int group_ = 0, track_ = 0, pad_track_ = -1, at_scene_ = -1;
    bool func_ = false;
    Files files_{*this};
    bool started_ = false;
    uint32_t touched_ms_ = 0;
    Roam roam_;
    Bench bench_;
    Ribbon ribbon_;
    uint32_t now_ = 0, drained_ms_ = 0, lights_ms_ = 0, turned_ms_ = 0, said_ms_ = 0, aiming_ = 0, stored_ = 0;
    int turned_knob_ = -1, undo_at_ = 0, undos_ = 0;
    Line said_;
    State undo_[kUndo], scenes_[16];
    uint32_t lit_[15] = {};
    float envelope_ = 0, gain_ = 0;
};

}  // namespace

ENAGA_APP(Machines)
