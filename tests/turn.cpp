// What turns the machines: the sound itself. A strike turns its machine, slower and slower; FREEZE stops it dead, REWIND
// takes it back, silence leaves it where it is.
#include <enaga/testing.hpp>

#include "../player.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    static Player p;
    t.check("init", p.init());
    defaults(p.state); p.state.global[kSpaceMix] = 0;
    p.state.global[kRate] = 100;
    while (!p.ready(0)) p.refresh();
    while (p.busy()) p.refresh();
    auto run = [&](double seconds) {                    // how far track 1 turned: seconds at full speed
        const uint32_t was = p.link.spun(0);
        float l[64], r[64];
        for (int i = 0; i < int(seconds * 750); i++) { for (int j = 0; j < 64; j++) l[j] = r[j] = 0; p.audio(l, r); }
        return double(int32_t(p.link.spun(0) - was)) / 65536;
    };
    t.check("still before it is struck", run(.5) == 0);
    p.strike(0, 1);
    const double first = run(.3), second = run(.3), third = run(.3);
    std::printf("turned %.3f, %.3f, %.3f\n", first, second, third);
    t.check("struck, it turns", first > .15);
    t.check("and slows", first > second && second > third && third >= 0);
    p.strike(0, 1);
    run(.3);
    p.held = 1u << kFreeze;
    run(.02);
    const double frozen = run(.3);
    p.held = 1u << kRewind;
    run(.02);
    const double back = run(.1);
    p.held = 0;
    std::printf("frozen %.3f, rewinding %.3f\n", frozen, back);
    t.check("FREEZE stops it", frozen == 0);
    t.check("REWIND takes it back", back < 0);
    run(6);
    t.check("it comes to rest", run(.5) == 0);
    for (int i = 0; i < 400 && !p.picture(0).turns(); i++) p.refresh();
    t.check("drawn from every side", p.picture(0).turns());
    const int before = p.view(0);
    p.turn();
    p.strike(0, 1);
    bool moved = false;
    for (int i = 0; i < 20; i++) { run(.05); p.turn(); moved = moved || p.view(0) != before; }
    t.check("and the picture turns with it", moved);
    return t.finish();
}
