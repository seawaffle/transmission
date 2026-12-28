#include "draw.hpp"

#include <enaga/dsp.hpp>
#include <enaga/string.h>

namespace machines {

using namespace enaga;

namespace {

inline float minf(float a, float b) { return a < b ? a : b; }

const char *glyph(char ch) {                            // five rows, each 0-7, the left pixel 4
    static const char letters[][6] = {"25755", "65656", "34443", "65556", "74647", "74644", "34553", "55755", "72227", "11152", "55655", "44447", "57755", "75555", "25552",
        "65644", "25563", "65655", "34216", "72222", "55557", "55552", "55775", "55255", "55222", "71247"};
    static const char digits[][6] = {"75557", "26227", "61247", "61216", "55711", "74616", "34757", "71222", "75757", "75716"};
    if (ch >= 'A' && ch <= 'Z') return letters[ch - 'A'];
    if (ch >= '0' && ch <= '9') return digits[ch - '0'];
    switch (ch) {
    case '.': return "00002";
    case ':': return "02020";
    case '-': return "00700";
    case '+': return "02720";
    case '/': return "11244";
    case '%': return "51245";
    case '#': return "57575";
    case '!': return "22202";
    case '>': return "42124";
    default: return "00000";
    }
}

}  // namespace

int tiny(Canvas &c, int x, int y, const char *text, int grey) {
    for (; *text; text++, x += 4) {
        const char *rows = glyph(*text);
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 3; i++) if ((rows[j] - '0') >> (2 - i) & 1) c.pixel(x + i, y + j, uint8_t(grey));
    }
    return x;
}

int tiny_width(const char *text) { return int(strlen(text)) * 4 - 1; }

int over(Canvas &c, int x, int y, const char *text, bool up, int dark, int light) {
    for (; *text; text++) {
        const char *rows = glyph(*text);
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 3; i++) {
                if (!((rows[j] - '0') >> (2 - i) & 1)) continue;
                const int px = up ? x + j : x + i, py = up ? y - i : y + j;
                if (px < 0 || px > 127 || py < 0 || py > 127) continue;
                uint8_t &p = c.data()[py * 128 + px];
                p = uint8_t(p > 7 ? dark : light);
            }
        if (up) y -= 4; else x += 4;
    }
    return up ? y : x;
}

void over_text(Canvas &c, int x, int y, const char *text, int scale) {
    for (; *text; text++, x += 4 * scale) {
        const char *rows = glyph(*text);
        for (int j = 0; j < 5 * scale; j++)
            for (int i = 0; i < 3 * scale; i++) {
                if (!((rows[j / scale] - '0') >> (2 - i / scale) & 1)) continue;
                const int px = x + i, py = y + j;
                if (px < 0 || px > 127 || py < 0 || py > 127) continue;
                uint8_t &p = c.data()[py * 128 + px];
                p = uint8_t(p > 7 ? 0 : 15);
            }
    }
}

void dashes(Canvas &c, int x0, int y0, int x1, int y1, int grey) {
    for (int i = 0; x0 + i <= x1 && y0 == y1; i++) if (i % 8 < 5) c.pixel(x0 + i, y0, uint8_t(grey));
    for (int i = 0; y0 + i <= y1 && x0 == x1; i++) if (i % 8 < 5) c.pixel(x0, y0 + i, uint8_t(grey));
}

void cross(Canvas &c, int x, int y, int grey) { c.rect(x - 2, y, 5, 1, uint8_t(grey)); c.rect(x, y - 2, 1, 5, uint8_t(grey)); }

void draw_cycle(Canvas &c, const Player &p, int cx, int cy, int chosen) {
    // Every dot's distance and direction from the middle, worked out once.
    constexpr int kR = 45;
    static uint8_t far[(2 * kR + 1) * (2 * kR + 1)], way[(2 * kR + 1) * (2 * kR + 1)];
    if (!far[0])
        for (int j = -kR; j <= kR; j++) for (int i = -kR; i <= kR; i++) {
            const int k = (j + kR) * (2 * kR + 1) + i + kR;
            far[k] = uint8_t(minf(255, dsp::sqrt(float(i * i + j * j)) * 4 + 1));
            way[k] = uint8_t(int(dsp::wrap(dsp::atan2(float(i), float(-j)) * .1591549f) * 256) & 255);
        }
    // Each ring as 256 places round: struck or not.
    static uint8_t ring[8][256];
    for (int t = 0; t < 8; t++) {
        const int16_t *v = p.state.track[t].v;
        const int steps = v[kSteps], from = p.playing() ? int(p.phase(t) * 256) : 0;
        for (int i = 0; i < 256; i++) {
            const int at = (i + from) & 255, s = at * steps / 256, within = at * steps - s * 256;
            ring[t][i] = !p.state.track[t].mute && strikes(steps, v[kHits], v[kShift], s) && within < 150 ? 1 : 0;
        }
    }
    for (int j = -kR; j <= kR; j++) for (int i = -kR; i <= kR; i++) {
        const int k = (j + kR) * (2 * kR + 1) + i + kR, d = far[k];
        if (d < 28 || d > 180) continue;
        const int t = (d - 28) / 19, in = (d - 28) % 19;
        if (t > 7) continue;
        const bool mine = t == chosen;
        int grey = in >= 8 && in < 12 ? (mine ? 7 : 10) : -1;                   // the ring's own line
        if (ring[t][way[k]] && in >= (mine ? 0 : 5) && in < (mine ? 18 : 15)) grey = mine ? 0 : 5;
        if (grey >= 0) c.pixel(cx + i, cy + j, uint8_t(grey));
    }
    c.rect(cx, cy - kR - 2, 1, kR - 4, 0);              // the hand
    c.rect(cx - 2, cy - kR - 3, 5, 2, 0);
    c.rect(cx - 2, cy - 2, 5, 5, 0);
}

void draw_knobs(Canvas &c, const Knobs &k, bool paper) {
    c.rect(0, 104, 128, 24, uint8_t(paper ? 1 : 0));
    if (!paper) c.rect(0, 104, 128, 1, 5);
    for (int i = 0; i < 4; i++) {
        if (!k.name[i]) continue;
        const int x = 2 + 32 * i;
        const bool hot = k.hot == i;
        tiny(c, x, 107, k.name[i], hot ? 15 : 8);
        if (strlen(k.value[i]) > 5) tiny(c, x, 116, k.value[i], hot ? 15 : 13);         // THROAT: it would run into the next
        else c.text(x, 115, k.value[i], uint8_t(hot ? 15 : 13));
        c.rect(x, 125, 28, 1, 3);
        c.rect(x, 124, int(k.part[i] * 27.5f) + 1, 2, uint8_t(hot ? 15 : 9));
    }
}

void draw_trail(Canvas &c, const Link &link, int y0, int h, uint32_t only, bool paper) {
    for (int i = 0; i < 128; i++) {
        const Link::Column &col = link.column(i);
        for (int k = 0; k < col.count; k++) {
            const Link::Mark &m = col.mark[k];
            const int y = y0 + h - 2 - m.y * (h - 1) / 128;
            int grey = m.grey - (i > 96 ? (i - 96) / 4 : 0);
            if (!(only >> m.track & 1u)) grey = grey > 4 ? 3 : 1;
            if (grey < 1) continue;
            const uint8_t g = uint8_t(paper ? 13 - grey * 13 / 15 : grey);
            c.pixel(127 - i, y, g);
            c.pixel(127 - i, y + 1, g);
        }
    }
}

const char *letter(char ch) { return glyph(ch); }

}  // namespace machines
