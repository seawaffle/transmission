#include "project.hpp"

#include <enaga/bytes.hpp>
#include <enaga/string.h>

namespace machines {

namespace {

constexpr uint8_t kMagic[4] = {'T', 'R', 'N', 'S'};
constexpr int kVersion = 4;                             // raise it only when old files could be misread, and go on reading them

// Each setting's number in the file, in the order of the Param and Global enums. A number is never changed or used again:
// a new setting takes the next free one, wherever it goes in the enum. tests/project.cpp holds a file from version 1.
// Gone: global 3, a DRIFT that changed settings where they were.
constexpr uint8_t kTrackIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 32, 31, 30, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44};
constexpr uint8_t kGlobalIds[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17};
static_assert(sizeof kTrackIds == kParams, "a new track setting needs a number here");
static_assert(sizeof kGlobalIds == kGlobals, "a new global setting needs a number here");

struct Out {
    uint8_t *to;
    uint32_t max, at = 0;
    bool ok = true;
    bool room(uint32_t n) { return ok = ok && at + n <= max; }
    void u8(uint32_t v) { if (room(1)) to[at++] = uint8_t(v); }
    void u16(uint32_t v) { if (room(2)) { enaga::bytes::store_le16(to + at, uint16_t(v)); at += 2; } }
    void u32(uint32_t v) { if (room(4)) { enaga::bytes::store_le32(to + at, v); at += 4; } }
};
struct In {
    const uint8_t *from;
    uint32_t size, at = 0;
    bool ok = true;
    bool room(uint32_t n) { return ok = ok && at + n <= size; }
    uint32_t u8() { return room(1) ? from[at++] : 0; }
    uint32_t u16() { if (!room(2)) return 0; const uint32_t v = enaga::bytes::load_le16(from + at); at += 2; return v; }
    uint32_t u32() { if (!room(4)) return 0; const uint32_t v = enaga::bytes::load_le32(from + at); at += 4; return v; }
};

int place_of(const uint8_t *ids, int count, uint32_t id) { for (int i = 0; i < count; i++) if (ids[i] == id) return i; return -1; }
int16_t within(int v, const enaga::ui::Param &p) { return int16_t(v < p.min ? p.min : v > p.max ? p.max : v); }

void write_state(Out &o, const State &s) {
    for (int16_t v : s.global) o.u16(uint16_t(v));
    o.u16(s.scale);
    o.u16(s.plot);
    o.u8(s.form);
    for (const TrackState &t : s.track) {
        for (int16_t v : t.v) o.u16(uint16_t(v));
        o.u16(t.seed);
        o.u16(t.tune);
        o.u8(t.works);
        o.u8(uint32_t(t.mute) | uint32_t(t.locked) << 1);
        if (t.locked) { o.u8(t.form); o.u16(t.plot); }
    }
}

struct Order { int track[256], tracks, global[256], globals; };        // where each stored value goes; -1: nowhere now

void read_state(In &i, State &s, const Order &o, uint32_t version) {
    defaults(s);                                        // for what the file doesn't have
    s.global[kSpaceMix] = 0;                            // but a set made before there was a SPACE was made dry
    for (int k = 0; k < o.globals; k++) { const int v = int16_t(i.u16()), p = o.global[k]; if (p >= 0) s.global[p] = within(v, kGlobalParams[p]); }
    s.scale = uint16_t(i.u16());
    if (version > 1) { s.plot = uint16_t(i.u16()); s.form = uint8_t(i.u8()); if (s.form >= kForms) s.form = kInterlock; }
    for (TrackState &t : s.track) {
        for (int k = 0; k < o.tracks; k++) { const int v = int16_t(i.u16()), p = o.track[k]; if (p >= 0) t.v[p] = within(v, kTrackParams[p]); }
        if (t.v[kHits] > t.v[kSteps]) t.v[kHits] = t.v[kSteps];
        t.seed = uint16_t(i.u16());
        t.tune = version > 1 ? uint16_t(i.u16()) : t.seed;      // one seed did for both
        t.works = version > 2 ? uint8_t(i.u8()) : uint8_t(kPlain);
        if (t.works >= kWorks) t.works = kPlain;
        const uint32_t bits = i.u8();
        t.mute = bits & 1;
        t.locked = version > 3 && (bits >> 1 & 1);
        if (t.locked) { t.form = uint8_t(i.u8()); t.plot = uint16_t(i.u16()); if (t.form >= kForms) t.form = kInterlock; }
    }
}

}  // namespace

uint32_t sum(const uint8_t *data, uint32_t bytes) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < bytes; i++) h = (h ^ data[i]) * 16777619u;
    return h;
}

uint32_t Project::write(uint8_t *out, uint32_t max) const {
    Out o{out, max};
    for (uint8_t c : kMagic) o.u8(c);
    o.u16(kVersion);
    for (int i = 0; i < kName; i++) o.u8(uint8_t(name[i]));
    o.u8(kParams);
    for (uint8_t id : kTrackIds) o.u8(id);
    o.u8(kGlobals);
    for (uint8_t id : kGlobalIds) o.u8(id);
    o.u32(stored);
    o.u16(uint16_t(at_scene));
    write_state(o, now);
    for (int i = 0; i < kScenes; i++) if (stored >> i & 1u) write_state(o, scenes[i]);
    o.u32(sum(out, o.at));
    return o.ok ? o.at : 0;
}

Project::Result Project::read(const uint8_t *in, uint32_t bytes) {
    In i{in, bytes};
    for (uint8_t c : kMagic) if (i.u8() != c) return kNotOne;
    const uint32_t version = i.u16();
    if (bytes < 10 || version == 0) return kNotOne;
    if (version > kVersion) return kNewer;
    if (sum(in, bytes - 4) != enaga::bytes::load_le32(in + bytes - 4)) return kNotOne;
    i.size = bytes - 4;
    for (int k = 0; k < kName; k++) { const uint32_t c = i.u8(); name[k] = c >= ' ' && c < 127 ? char(c) : 0; }
    name[kName] = 0;
    static Order order;
    order.tracks = int(i.u8());
    for (int k = 0; k < order.tracks; k++) order.track[k] = place_of(kTrackIds, kParams, i.u8());
    order.globals = int(i.u8());
    for (int k = 0; k < order.globals; k++) order.global[k] = place_of(kGlobalIds, kGlobals, i.u8());
    stored = i.u32() & 0xffffu;
    at_scene = int16_t(i.u16());
    if (at_scene < 0 || at_scene >= kScenes || !(stored >> at_scene & 1u)) at_scene = -1;
    read_state(i, now, order, version);
    for (int k = 0; k < kScenes; k++) { if (stored >> k & 1u) read_state(i, scenes[k], order, version); else defaults(scenes[k]); }
    return i.ok && i.at == i.size ? kGood : kNotOne;
}

}  // namespace machines
