// DEAL's page: every form makes a full page and no two are alike, nor two deals of one form; one band is printed a frame; a
// track that crosses changes its own band and no other; a strike moves its own band; a muted track's is dim.
#include <enaga/testing.hpp>

#include "../poster.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static uint8_t px[128 * 128], was[128 * 128];
    enaga::Canvas c(px);
    static Poster poster;
    Poster::Band b[8];
    auto all = [&](int form, uint32_t seed) { for (Poster::Band &k : b) k = {uint8_t(form), seed, false, 0, 0, false, 7}; };
    auto draw = [&](int n) { while (n--) { c.clear(0); poster.draw(c, b); } };
    auto keep = [&] { for (int i = 0; i < 128 * 128; i++) was[i] = px[i]; };
    auto changed = [&](int band) { int n = 0; for (int y = Poster::kTop + band * 91 / 8; y < Poster::kTop + (band + 1) * 91 / 8; y++) for (int x = 0; x < 128; x++) n += px[y * 128 + x] != was[y * 128 + x]; return n; };
    auto others = [&](int band) { int n = 0; for (int i = 0; i < 8; i++) if (i != band) n += changed(i); return n; };

    bool full = true, inside = true, differ = true, crops = true;
    for (int form = 0; form < kForms; form++) {
        for (uint32_t seed = 1; seed < 60; seed++) {
            all(form, seed * 1103);
            draw(24);
            int ink = 0, moved = 0;
            for (int i = 0; i < 128 * 128; i++) {
                const bool in = i >= Poster::kTop * 128 && i < (Poster::kTop + Poster::kHigh) * 128;
                ink += px[i] > 0;
                inside = inside && (in || !px[i]);
                moved += px[i] != was[i];
            }
            if (seed == 1) std::printf("form %d: %d of %d inked\n", form, ink, 128 * 91);
            full = full && ink > 128 * 91 / 6 && ink < 128 * 91 * 9 / 10;
            if (seed > 1) crops = crops && moved > 400; else differ = differ && moved > 1500;
            keep();
        }
    }
    t.check("every form fills the page, and not solid", full);
    t.check("it keeps to its part of the screen", inside);
    t.check("no form looks like the one before", differ);
    t.check("nor one deal of a form like the next", crops);

    all(kDuet, 5);
    draw(24);
    keep();
    all(kSwarm, 6);
    draw(1);
    t.check("one band is printed a frame", changed(0) > 0 && others(0) == 0);
    draw(24);
    keep();
    b[3] = {kFault, 9, false, 0, 0, false, 8};
    draw(24);
    t.check("a track that crosses changes its band alone", changed(3) > 100 && others(3) == 0);
    keep();
    b[5].strikes = 1;
    b[5].loud = 1;
    draw(1);
    t.check("a strike moves its band alone", changed(5) > 100 && others(5) == 0);
    draw(60);
    t.check("and it comes to rest where it was", changed(5) == 0);
    b[6].mute = true;
    draw(1);
    int brightest = 0;
    for (int y = Poster::kTop + 6 * 91 / 8; y < Poster::kTop + 7 * 91 / 8; y++) for (int x = 0; x < 128; x++) brightest = px[y * 128 + x] > brightest ? px[y * 128 + x] : brightest;
    t.check("a muted track's band is dim", brightest == 4);
    // Locked: a tab with its number, and the old word stays whatever is dealt. Until another track is there.
    all(kDuet, 5); draw(24); draw(30);
    keep();
    b[2].locked = true;
    draw(1);
    t.check("locking shows in its own band", changed(2) > 60 && others(2) == 0);
    keep();
    for (Poster::Band &k : b) { k.form = kIslands; k.seed = 91; if (!k.locked) k.track++; }
    draw(40);
    t.check("a deal leaves a locked band as it is, and changes the rest", changed(2) == 0 && others(2) > 1000);
    keep();
    b[2].locked = false;
    draw(40);
    t.check("unlocked, it belongs to the set again", changed(2) > 100 && others(2) == 0);
    b[2].locked = true; draw(5); keep();
    b[2].track++; b[2].form = kSwarm;
    draw(40);
    t.check("another track under the lock is shown", changed(2) > 50);
    return t.finish();
}
