// A machine's portrait: a solid shape made from its settings, inked in two tones as a photocopy would be, then kept as
// the transform of its blocks so it can be drawn with as much or as little data as its sound is getting. It is kept from
// sixteen sides, so that it can turn.
#pragma once

#include "mesh.hpp"
#include "params.hpp"

namespace machines {

namespace sheet {
constexpr int kW = 128, kH = 96, kB = 16, kMost = 900;  // the picture, its blocks, and the most numbers kept
struct Entry { int16_t value; uint16_t block; uint8_t u, v; };
}

// Where a portrait is made, one side at a time. Main context.
class Easel {
public:
    void start(const TrackState &t);                    // a machine, from its first side
    void side(int view);                                // the same one, turned
    bool work();                                        // some milliseconds of it; true while there is more
private:
    friend class Picture;
    void ink();
    float marks(float X, float Y, float Z) const;
    void encode();
    Shape s_;
    Mesh mesh_;
    float *depth_ = nullptr, turn_ = 0;
    int stage_ = 0, count_ = 0;
    uint8_t ink_[sheet::kW * sheet::kH];
    sheet::Entry numbers_[sheet::kMost];                // strongest first
};

class Picture {
public:
    static constexpr int kW = sheet::kW, kH = sheet::kH, kB = sheet::kB, kMost = sheet::kMost;
    static constexpr int kViews = 16;                   // over the part of a turn after which it looks the same
    ~Picture();
    void show(const Easel &from);                       // a new machine: its first side
    void add(const Easel &from);                        // and each of the others
    bool ready() const { return have_ > 0; }
    int have() const { return have_; }
    bool turns() const { return have_ == kViews; }
    int view(float turn) const;                         // which side shows when it has turned this far
    // Rebuilds a side from its `keep` strongest numbers. 0-255, 255 ink. `slip` moves the blocks' reading, as a bad copy does.
    void draw(int view, int keep, uint8_t *ink, int slip = 0) const;
private:
    struct Side { uint8_t ink[kW * kH]; int count; sheet::Entry numbers[kMost]; };
    Side *sides_[kViews] = {};
    int have_ = 0;
    float period_ = 1;
};

}  // namespace machines
