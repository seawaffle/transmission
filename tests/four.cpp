// Four at a time gives what one at a time gives, to the last bit.
#include <enaga/testing.hpp>

#include <cstring>

#include "../four.hpp"
#include "../machine.hpp"

using namespace enaga::testing;
using namespace machines;

int main() {
    Checks t;
    Rng dice(3);
    bool powers = true, sines = true;
    for (int i = 0; i < 400000; i++) {
        float x[4], y[4];
        const float reach = i & 1 ? 200 : i & 2 ? 8 : 1;
        for (float &v : x) v = (dice.unit() * 2 - 1) * reach;
        if (i < 80) x[i & 3] = float(i / 4 - 10) * .25f;                        // the edges themselves
        exp2(Four::at(x)).to(y);
        for (int k = 0; k < 4; k++) { const float one = enaga_exp2(x[k]); powers = powers && !std::memcmp(&one, &y[k], 4); }
        sin_turns(Four::at(x)).to(y);
        for (int k = 0; k < 4; k++) { const float one = enaga_sin_turns(x[k]); sines = sines && !std::memcmp(&one, &y[k], 4); }
    }
    t.check("powers of two", powers);
    t.check("sines", sines);
    return t.finish();
}
