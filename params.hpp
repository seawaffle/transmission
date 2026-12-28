// Every setting, as whole numbers the knobs step through, and what each means to the engine.
#pragma once

#include <enaga/ui.hpp>
#include <stdint.h>

#include "copy.hpp"
#include "link.hpp"

namespace machines {

enum Param {                                            // a track's, page by page, four knobs a group
    kBody, kPitch, kFall, kLand, kLength, kSpread, kEdge, kBreath,          // MACHINE: rendered
    kMallet, kMaterial, kRingOut, kPlace, kPair, kBend, kVary, kGesture,         // STRIKE: live, but for GESTURE
    kSteps, kHits, kShift, kChance, kDiv, kNotes, kAccent, kRest,                // PATTERN
    kFrame, kStick, kKeep, kDamage,                                              // COPY: rendered
    kNeed, kHold, kMiss, kPan,                                                   // NEED
    kLevel,                                                                      // MIXER, all eight side by side
    kShape, kSpeed, kTo, kDepth, kShape2, kSpeed2, kTo2, kDepth2,                 // MOD: two of them
    kTrick, kSpan, kDeep, kOften,                                                // TRICK: TYPE, TIME, DEPTH, CHANCE
    kParams
};
enum Global { kRate, kHunger, kKin, kTempo, kSwing, kTuning, kMaster, kWide, kBusy, kNear, kLeave, kSize, kRatio, kDecay, kSpaceMix, kDrift, kStray, kGlobals };

struct TrackState {
    int16_t v[kParams];
    uint16_t seed;                                      // the machine's chance: its body, its picture
    uint16_t tune;                                      // the pattern's: its melody, and which phrases it rests
    uint8_t works;                                      // what kind of works it has: a Works, dealt, never a knob
    bool mute;
    bool locked;                                        // a deal of the whole set, and DRIFT, leave it as it is
    uint8_t form;                                       // while locked: the form it goes by, whatever the set's is by now
    uint16_t plot;
};
// How a machine is made inside, which is how it sounds as it comes apart.
enum Works { kPlain, kDrips, kSpray, kCatches, kGroans, kPurrs, kWorks };
extern const char *const kWorksNames[kWorks];
constexpr int kDamageMost = 10;                         // DAMAGE's last

// How a set is laid out in time. Dealt, never a knob: BUSY works inside whichever it is.
enum Form { kInterlock, kDuet, kSwarm, kProcession, kCascade, kFault, kIslands, kForms };
extern const char *const kFormNames[kForms];

struct State {
    static constexpr int kTracks = Link::kTracks;
    TrackState track[kTracks];
    int16_t global[kGlobals];
    uint16_t scale;                                     // the seed of the set's own tuning
    uint16_t plot;                                      // and of what its form leaves out
    uint8_t form;
    uint8_t form_of(int t) const { return track[t].locked ? track[t].form : form; }
    uint16_t plot_of(int t) const { return track[t].locked ? track[t].plot : plot; }
    void lock(int t, bool on) { track[t].locked = on; track[t].form = form; track[t].plot = plot; }
    bool any_locked() const { for (const TrackState &t : track) if (t.locked) return true; return false; }
};

extern const enaga::ui::Param kTrackParams[kParams];
extern const enaga::ui::Param kGlobalParams[kGlobals];
void defaults(State &s);
bool rendered(int param);                               // whether changing it makes the sound again
bool same_sound(const TrackState &a, const TrackState &b);     // as rendered: PITCH only by octaves

// MOD. A modulator is a shape at a speed; it moves one setting, DEPTH either way. Each gives -1 to 1, but STARVE 0 to 1.
enum Wave { kWave, kRamp, kStepped, kWalk, kStarved, kShapes };
constexpr int kMods = 2, kTargets = 28;
extern const uint8_t kTargetParams[kTargets];           // what TO's numbers stand for: only ever added to
inline int mod_of(int k, int param) { return param + 4 * k; }                    // kShape to kDepth, of modulator k
inline int target(const TrackState &t, int k) { return t.v[mod_of(k, kDepth)] ? kTargetParams[t.v[mod_of(k, kTo)]] : -1; }     // or -1: off
int cycle_of(int speed);                                // SPEED in ticks
float reach_of(int param);                              // how far DEPTH 100 moves a setting
// A setting that is in the sound itself can't move while it plays. So the sound is also made four other ways, along what
// the modulators do, and each strike takes the nearest.
constexpr int kWays = 4;
bool has_ways(const TrackState &t);
TrackState way(const TrackState &t, int k);             // the settings of one
int nearest_way(const TrackState &t, const float *m);   // the one for where the modulators are
bool same_ways(const TrackState &a, const TrackState &b);

// The engine's units.
struct Plan { Recipe recipe; Damage damage; int frame; };
Plan plan(const TrackState &t);
Trick trick(const TrackState &t, int tempo);            // CHANCE is the player's
int span_of(int time);                                  // TRICK's TIME in ticks
Touch touch(const TrackState &t);                       // as set: a strike varies it
float pitch_hz(int pitch);                              // PITCH in Hz; the sound is rendered at its octave's root
int root_of(int pitch);
float rate_of(float value);                             // RATE as numbers a slot
float size_of(int value);                               // SIZE in slots, 10.7 ms each
float drift_seconds(int value);                         // DRIFT 1-100: how often each track moves, on average
float decay_of(int value);                              // DECAY in seconds; 0 at the top: never
int ticks_of(int div);                                  // DIV in ticks, 96 a quarter note
bool strikes(int steps, int hits, int shift, int i);    // the pattern: hits spread evenly over steps
float degree(uint16_t scale, int note);                 // a note of the set's tuning, as a ratio: 0 the root, below 0 under it

}  // namespace machines
