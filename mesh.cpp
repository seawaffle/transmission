#include "mesh.hpp"

#include <enaga/dsp.hpp>

namespace machines {

using namespace enaga;

namespace {
inline float least(float a, float b) { return a < b ? a : b; }
inline float most(float a, float b) { return a > b ? a : b; }
constexpr int kRound = 129, kLong = 14;                 // eight blades of sixteen points, and the first again
struct P { float x, y, z; };
P grid[kLong][kRound];
}

void Mesh::begin(const Shape &s, float *to) {
    s_ = s; to_ = to; part_ = 0;
    for (int i = 0; i < kW * (kH + 1); i++) { to[3 * i] = 9; to[3 * i + 1] = to[3 * i + 2] = 0; }
}

// Is this point of the solid cut away? Rings of slots, with spokes left as bridges; and the hollow's holes.
inline bool Mesh::cut(float X, float Y, float Z) const {
    const float inv = 1 / s_.scale, w = s_.sx * Y + s_.cx * Z;
    float x = (s_.cy * X + s_.sy * w) * inv, y = (s_.cx * Y - s_.sx * Z) * inv, z = (-s_.sy * X + s_.cy * w) * inv;
    if (s_.kind == kHollow) { const float ay = dsp::abs(y) - .55f, w2 = x * x + z * z; if (w2 < .2401f) return ay * ay + z * z < .0289f; }   // the tube: its holes only
    if (s_.kind == kCluster) { if (x < 0) { x = -x; z = -z; } x -= .5f; }
    const float r2 = x * x + z * z;
    // What is round all the way about has windows in it, or nobody would see it turn.
    const float band = y * 2.5f + 8;
    const bool window = s_.kind == kGong ? r2 > .20f && r2 < .70f : s_.kind == kThroat && r2 > .012f && dsp::abs(band - float(int(band)) - .5f) < .27f;
    if (r2 < .0784f && !window) return false;
    const float ir = dsp::rsqrt(r2), r = r2 * ir, q = r * s_.slots;
    const bool slot = r2 >= .0784f && dsp::abs(q - float(int(q)) - .5f) <= .02f * s_.slots;
    if (!slot && !window) return false;
    const float turn = s_.twist * y * .159f, c = dsp::cos_turns(turn), s = dsp::sin_turns(turn);
    const float ux = (c * x - s * z) * ir, uz = (s * x + c * z) * ir;
    float cn = ux, sn = uz;
    for (int i = 1; i < s_.n; i++) { const float t = cn * ux - sn * uz; sn = cn * uz + sn * ux; cn = t; }
    return (slot && cn < .72f) || (window && cn > .15f);
}

void Mesh::triangle(const V3 *a, const V3 *b, const V3 *c, bool slots) {
    const float area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (dsp::abs(area) < 1e-4f) return;
    int x0 = int(most(0, least(a->x, least(b->x, c->x))) + .999f), x1 = int(least(float(kW - 1), most(a->x, most(b->x, c->x))));
    int y0 = int(most(0, least(a->y, least(b->y, c->y))) + .999f), y1 = int(least(float(kH), most(a->y, most(b->y, c->y))));
    if (x0 > x1 || y0 > y1) return;
    const float inv = 1 / area;
    const float ux = (c->y - a->y) * inv, uy = -(c->x - a->x) * inv, vx = -(b->y - a->y) * inv, vy = (b->x - a->x) * inv;
    for (int y = y0; y <= y1; y++) {
        float u = (float(x0) - a->x) * ux + (float(y) - a->y) * uy, v = (float(x0) - a->x) * vx + (float(y) - a->y) * vy;
        float *o = to_ + 3 * (kW * y + x0);
        for (int x = x0; x <= x1; x++, u += ux, v += vx, o += 3) {
            if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f) continue;
            const float z = a->z + u * (b->z - a->z) + v * (c->z - a->z);
            if (z >= o[0]) continue;
            if (slots && cut((float(x) - 64) / 48 - s_.ox, (48 - float(y)) / 48 - s_.oy, 2.4f - z)) continue;
            o[0] = z;
            o[1] = a->nx + u * (b->nx - a->nx) + v * (c->nx - a->nx);
            o[2] = a->ny + u * (b->ny - a->ny) + v * (c->ny - a->ny);
        }
    }
}

// The grid as it stands, `rows` along the profile by `round` round the axle: turned, faced and drawn.
void Mesh::skin(int rows, int round, bool slots) {
    const float k = 48 * s_.scale;
    static P at[kLong][kRound];
    static V3 seen[kLong][kRound];
    for (int i = 0; i < rows; i++)
        for (int j = 0; j <= round; j++) {
            const P &p = grid[i][j];
            P &q = at[i][j];
            q.x = s_.cy * p.x - s_.sy * p.z;
            const float w = s_.sy * p.x + s_.cy * p.z;
            q.y = s_.sx * w + s_.cx * p.y;
            q.z = s_.cx * w - s_.sx * p.y;
        }
    for (int i = 0; i < rows; i++)
        for (int j = 0; j <= round; j++) {
            const P &l = at[i][j ? j - 1 : flat_ ? 0 : round - 1], &r = at[i][j < round ? j + 1 : flat_ ? j : 1], &u = at[i ? i - 1 : 0][j], &d = at[i + 1 < rows ? i + 1 : i][j];
            const float ax = r.x - l.x, ay = r.y - l.y, az = r.z - l.z, bx = d.x - u.x, by = d.y - u.y, bz = d.z - u.z;
            float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
            float inv = dsp::rsqrt(nx * nx + ny * ny + nz * nz + 1e-14f);
            if (nz < 0) inv = -inv;                     // always towards the eye
            seen[i][j] = {64 + 48 * s_.ox + k * at[i][j].x, 48 - 48 * s_.oy - k * at[i][j].y, 2.4f - s_.scale * at[i][j].z, nx * inv, ny * inv};
        }
    for (int i = 0; i + 1 < rows; i++)
        for (int j = 0; j < round; j++) {
            const V3 *a = &seen[i][j], *b = a + 1, *c = &seen[i + 1][j], *d = c + 1;
            triangle(a, b, c, slots);
            triangle(b, d, c, slots);
        }
}

// A profile, radius and height in pairs, swept round.
void Mesh::turned(const float *profile, int rows, int round, bool slots, float shift) {
    for (int j = 0; j <= round; j++) {
        const float c = dsp::cos_turns(float(j) / float(round)), s = dsp::sin_turns(float(j) / float(round));
        for (int i = 0; i < rows; i++) grid[i][j] = {profile[2 * i] * c + shift, profile[2 * i + 1], profile[2 * i] * s};
    }
    skin(rows, round, slots);
}
void Mesh::hoop(float radius, float height, float thick, int round, bool slots, float shift) {
    float p[18];
    for (int i = 0; i < 9; i++) { p[2 * i] = radius + thick * dsp::cos_turns(float(i) / 8); p[2 * i + 1] = height + thick * dsp::sin_turns(float(i) / 8); }
    turned(p, 9, round, slots, shift);
}

float Mesh::blade(float cn) const { const float u = .5f + .5f * cn, v = u * u; return v * v * u; }

// Blades pulled out of a core: over the top, down the edge, and underneath.
void Mesh::blades(int side, int strip) {
    const int per = s_.n < 5 ? 18 : 16, round = s_.n * per;
    const int rows = strip == 1 ? 4 : 7;
    static const float along[7] = {.02f, .2f, .4f, .58f, .75f, .89f, 1};
    auto out = [&](float b, float y) { return .2f + (s_.reach + .25f) * b * (s_.kind == kWires ? 1 / (1 + 3 * y * y) : dsp::exp(-5 * y * y)); };
    auto tall = [&](float b, float r) { return (s_.thick + .1f - .2f * least(r, 1)) * (1.2f + .3f * b); };
    for (int j = 0; j <= round; j++) {
        const float a = float(j) / float(round), b = blade(dsp::cos_turns(float(j % per) / float(per)));
        float reach = out(b, 0);
        reach = out(b, tall(b, reach));
        const float top = tall(b, reach);
        for (int i = 0; i < rows; i++) {
            float r, y;
            if (strip == 1) { y = top * (1 - 2 * float(i) / 3); r = out(b, y); }
            else { r = reach * along[i]; y = strip ? -tall(b, r) : tall(b, r); }
            const float at = a - s_.twist * y * .159f, x = r * dsp::cos_turns(at);
            const float z = r * dsp::sin_turns(at);
            grid[i][j] = side == 0 ? P{x, y, z} : side > 0 ? P{x + .5f, y, z} : P{-x - .5f, y, -z};
        }
    }
    skin(rows, round, true);
}

bool Mesh::work() {
    static const float gong[] = {.001f, .29f, .1f, .27f, .19f, .21f, .25f, .12f, .32f, .07f, .5f, .09f, .7f, .128f, .92f, .185f};
    static const float under[] = {.001f, -.25f, .1f, -.23f, .19f, -.17f, .25f, -.08f, .32f, -.034f, .5f, -.01f, .7f, .028f, .92f, .085f};
    const int step = part_++;
    const int pair = s_.kind == kCluster;               // two of them, half a turn apart
    switch (step) {
    case 0: {                                           // the axle and its collars
        const float axle[] = {.001f, s_.rod, .04f, s_.rod, .04f, -s_.rod, .001f, -s_.rod};
        turned(axle, 4, 10, false, 0);
        for (int k = -1; k < 2; k += 2) {
            const float y = s_.rod * .55f * float(k), c[] = {.2f, y - .045f, .2f, y + .045f, .28f, y + .045f, .28f, y - .045f, .2f, y - .045f};
            for (int i = 0; i < 4; i++) turned(c + 2 * i, 2, 26, false, 0);
        }
        return true;
    }
    case 1: hoop(s_.ring, 0, .05f, 40, true, pair ? .5f : 0); if (pair) hoop(s_.ring, 0, .05f, 40, true, -.5f); return true;
    default: if (step < (pair ? 8 : 5)) break; return false;
    }
    const int strip = (step - 2) % 3;
    float p[2 * kLong];
    switch (s_.kind) {
    case kGong: if (strip == 0) turned(gong, 8, 56, true, 0); else if (strip == 1) turned(under, 8, 56, true, 0); else hoop(1, .22f, .1f, 56, true, 0); break;
    case kBar: {
        // A box, six faces, each its own grid so that its edges stay hard.
        const float ex = 1.35f, ey = .15f, ez = .36f;
        for (int f = 2 * strip; f < 2 * strip + 2; f++) {
            const float w = f & 1 ? -1 : 1;
            for (int i = 0; i < 5; i++) for (int j = 0; j <= 8; j++) {
                const float a = float(i) * .5f - 1, b = float(j) * .25f - 1;
                grid[i][j] = f < 2 ? P{b * ex, w * ey, a * ez} : f < 4 ? P{b * ex, a * ey, w * ez} : P{w * ex, a * ey, b * ez};
            }
            flat_ = true; skin(5, 8, true); flat_ = false;
        }
        break;
    }
    case kHollow: {
        const float r[] = {.48f, .36f}, c[] = {.36f, 1.15f, .48f, 1.15f, .36f, -1.15f, .48f, -1.15f};
        if (strip < 2) { for (int i = 0; i < 6; i++) { p[2 * i] = r[strip]; p[2 * i + 1] = 1.15f - .46f * float(i); } turned(p, 6, 44, true, 0); }
        else { turned(c, 2, 44, false, 0); turned(c + 4, 2, 44, false, 0); }
        break;
    }
    case kGlass: {                                      // a bowl with a scalloped lip
        const int round = s_.n * 12;
        for (int j = 0; j <= round; j++) {
            const float lip = .28f + .3f * blade(dsp::cos_turns(float(j % 12) / 12)), shell = strip == 0 ? .985f : strip == 1 ? .915f : 0;
            for (int i = 0; i < 9; i++) {
                float y, l = shell;
                if (strip == 2) { if (i > 1) continue; y = lip; l = i ? .985f : .915f; }
                else { const float t = float(i) / 8; y = lip - (lip + l * .999f) * t * t * (1.6f - .6f * t); }
                const float r = dsp::sqrt(most(1e-6f, l * l - y * y)), at = float(j) / float(round) - s_.twist * .068f;
                grid[i][j] = {r * dsp::cos_turns(at), y, r * dsp::sin_turns(at)};
            }
        }
        skin(strip == 2 ? 2 : 9, round, true);
        break;
    }
    case kSkin:
        if (strip == 0) {                               // the wall, with a lug down each blade
            const int per = 14, round = s_.n * per;
            for (int j = 0; j <= round; j++) {
                const float b = blade(dsp::cos_turns(float(j % per) / float(per)));
                for (int i = 0; i < 6; i++) {
                    const float y = .4f - .16f * float(i), r = b > .8f ? .88f : .74f, at = float(j) / float(round) - s_.twist * y * .159f;
                    grid[i][j] = {r * dsp::cos_turns(at), y, r * dsp::sin_turns(at)};
                }
            }
            skin(6, round, false);
        }
        else if (strip == 1) for (int k = -1; k < 2; k += 2) { for (int i = 0; i < 6; i++) { p[2 * i] = .001f + .148f * float(i); p[2 * i + 1] = .42f * float(k); } turned(p, 6, 48, true, 0); }
        else for (int k = -1; k < 2; k += 2) {
            const float y = .4f * float(k), c[] = {.75f, y - .06f, .89f, y - .06f, .89f, y + .06f, .75f, y + .06f};
            for (int i = 0; i < 3; i++) turned(c + 2 * i, 2, 48, false, 0);
        }
        break;
    case kThroat:
        if (strip < 2) {
            for (int i = 0; i < 13; i++) { const float y = (strip ? 0 : 1.2f) - .1f * float(i); p[2 * i] = .34f + .17f * dsp::cos_turns(y * 1.9f) * (1 - .4f * dsp::abs(y)); p[2 * i + 1] = y; }
            turned(p, 13, 44, true, 0);
        } else for (int k = -1; k < 2; k += 2) { const float c[] = {.001f, 1.2f * float(k), .30f, 1.2f * float(k)}; turned(c, 2, 44, true, 0); }
        break;
    default:
        blades(!pair ? 0 : step < 5 ? 1 : -1, strip);
        if (strip == 1) {                               // the core
            for (int i = 0; i < 9; i++) { p[2 * i] = .001f + .19f * dsp::sin_turns(float(i) / 16); p[2 * i + 1] = .6f * dsp::cos_turns(float(i) / 16); }
            turned(p, 9, 20, false, !pair ? 0 : step < 5 ? .5f : -.5f);
        }
    }
    return true;
}

}  // namespace machines
