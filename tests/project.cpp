// Saving: the file comes back exactly, whatever is wrong with one is noticed, and files from before and after this
// version load what they share with it. Then the menu, on a card that fills, fails and goes away.
#include <enaga/testing.hpp>
#include <cstdlib>
#include <cstring>

#include "../deal.hpp"
#include "../files.hpp"

using namespace enaga::testing;
using namespace machines;

namespace {

struct Set : Files::Holder {
    State now, scenes[16];
    uint32_t stored = 0;
    int at = -1, news = 0;
    Rng dice{5};
    std::string said;
    Set() { defaults(now); for (State &s : scenes) defaults(s); deal(now, dice); }
    void give(Project &p) const override { p.now = now; for (int i = 0; i < 16; i++) p.scenes[i] = scenes[i]; p.stored = stored; p.at_scene = at; }
    void take(const Project &p) override { now = p.now; for (int i = 0; i < 16; i++) scenes[i] = p.scenes[i]; stored = p.stored; at = p.at_scene; }
    void fresh() override { stored = 0; at = -1; deal(now, dice); news++; }
    void say(const char *t) override { said = t; }
};
bool same(const State &a, const State &b) {
    if (std::memcmp(a.global, b.global, sizeof a.global) || a.scale != b.scale || a.plot != b.plot || a.form != b.form) return false;
    for (int i = 0; i < 8; i++) if (std::memcmp(a.track[i].v, b.track[i].v, sizeof a.track[i].v) || a.track[i].seed != b.track[i].seed || a.track[i].tune != b.track[i].tune || a.track[i].works != b.track[i].works || a.track[i].mute != b.track[i].mute || a.track[i].locked != b.track[i].locked || (a.track[i].locked && (a.track[i].form != b.track[i].form || a.track[i].plot != b.track[i].plot))) return false;
    return true;
}
std::string at(const char *name) { return std::string(enaga::files::data_folder()) + "/" + name + ".TRN"; }

}  // namespace

int main() {
    Checks t;
    static Project a, b;
    static uint8_t bytes[Project::kMaxBytes], other[Project::kMaxBytes];
    Rng g(77);
    defaults(a.now);
    deal(a.now, g);
    a.now.track[3].mute = true;
    a.now.lock(3, true); a.now.lock(6, true);
    a.now.form = uint8_t((a.now.form + 1) % kForms); a.now.plot++;          // dealt since
    for (int i = 0; i < 16; i++) { defaults(a.scenes[i]); if (i % 3 == 0) { deal(a.scenes[i], g); a.stored |= 1u << i; } }
    a.at_scene = 6;
    std::strcpy(a.name, "KETUM");
    const uint32_t n = a.write(bytes, sizeof bytes);
    std::printf("%u bytes with six scenes\n", n);
    t.check("written", n > 0);
    t.check("read", b.read(bytes, n) == Project::kGood);
    t.check("the same set", same(a.now, b.now) && b.stored == a.stored && b.at_scene == 6 && !std::strcmp(b.name, "KETUM"));
    bool scenes = true;
    for (int i = 0; i < 16; i++) scenes = scenes && same(a.scenes[i], b.scenes[i]);
    t.check("the same scenes", scenes);
    t.check("sixteen scenes fit", [&] { Project c = a; c.stored = 0xffff; return c.write(other, sizeof other) > 0; }());
    t.check("no room is noticed", a.write(other, 500) == 0);

    // Damage: cut short anywhere, or one bit wrong anywhere, it is refused and nothing breaks.
    int missed = 0;
    for (uint32_t i = 0; i < n; i += 7) missed += b.read(bytes, i) == Project::kGood;
    std::memcpy(other, bytes, n);
    for (uint32_t i = 0; i < n; i++) { other[i] ^= uint8_t(1 << i % 8); missed += b.read(other, n) == Project::kGood; other[i] = bytes[i]; }
    t.check("damage is noticed", missed == 0);

    // A later version of the format says so; settings unknown here are passed over, missing ones take their defaults.
    auto seal = [&](uint32_t size) { const uint32_t s = sum(other, size - 4); for (int i = 0; i < 4; i++) other[size - 4 + i] = uint8_t(s >> 8 * i); };
    std::memcpy(other, bytes, n);
    other[4] = 5;
    seal(n);
    t.check("a later format is recognized", b.read(other, n) == Project::kNewer);
    std::memcpy(other, bytes, n);
    other[15 + kEdge] = 200;                            // EDGE's number, now one this version has never heard of
    seal(n);
    t.check("an unknown setting is passed over", b.read(other, n) == Project::kGood);
    bool rest = true;
    for (int i = 0; i < 8; i++) for (int p = 0; p < kParams; p++) rest = rest && b.now.track[i].v[p] == (p == kEdge ? kTrackParams[p].initial : a.now.track[i].v[p]);
    t.check("and a missing one takes its default", rest);
    std::memcpy(other, bytes, n);
    for (uint32_t i = 100; i < n - 4; i++) other[i] = 0xff;
    seal(n);
    b.read(other, n);
    bool inside = true;
    for (int i = 0; i < 8; i++) for (int p = 0; p < kParams; p++) inside = inside && b.now.track[i].v[p] >= kTrackParams[p].min && b.now.track[i].v[p] <= kTrackParams[p].max;
    t.check("nonsense is held to its range", inside);

    // The file kept from version 1. If this fails, people's projects no longer load.
    if (std::getenv("WRITE_V1")) { std::FILE *f = std::fopen("tests/v1.trn", "wb"); std::fwrite(bytes, 1, n, f); std::fclose(f); }
    std::FILE *f = std::fopen(input("v1.trn").c_str(), "rb");
    t.check("v1.trn is there", f != nullptr);
    if (f) {
        const size_t got = std::fread(other, 1, sizeof other, f);
        std::fclose(f);
        t.check("version 1 still loads", b.read(other, uint32_t(got)) == Project::kGood);
        // Its first 32 track settings and 12 global ones, by their numbers in the file: what it held when it was made.
        // Number 3, the old DRIFT, was 0 in it and is gone.
        uint32_t all = 0;
        auto add = [&](const State &q) { for (int i = 0; i <= kLeave; i++) { if (i == kTempo) all *= 31; all = all * 31 + uint16_t(q.global[i]); } for (const TrackState &k : q.track) { for (int p = 0; p < kMiss; p++) all = all * 31 + uint16_t(k.v[p]); all = (all * 31 + uint16_t(k.v[kLevel])) * 31 + uint16_t(k.v[kPan]); all = all * 31 + k.seed; } all = all * 31 + q.scale; };
        add(b.now);
        for (int i = 0; i < 16; i++) if (b.stored >> i & 1u) add(b.scenes[i]);
        std::printf("v1.trn adds up to 0x%08x\n", all);
        static_assert(kParams == 45 && kGlobals == 17, "new settings: make the sum above skip them, and leave v1.trn alone");
        t.check("as it was", !std::strcmp(b.name, "KETUM") && b.stored == 0x9249 && b.now.track[3].mute && b.now.form == kInterlock && b.now.global[kSpaceMix] == 0 && b.now.global[kDrift] == 0 && b.now.global[kStray] == kGlobalParams[kStray].initial && b.now.track[2].works == kPlain && b.now.track[5].tune == b.now.track[5].seed && b.now.track[5].v[kMiss] == kSkip && b.now.track[5].v[kTrick] == kNoTrick && b.now.track[5].v[kOften] == 100 && all == 0x8b103dd5u);
    }

    // ---- the card
    static Set s;
    static Files x(s);
    auto press = [&](std::initializer_list<int> keys) { for (int k : keys) { x.key(k); run_files(); } };
    x.save();
    t.check("no card: it says so", s.said == "NO CARD" && !x.name()[0] && x.changed());
    insert_card();
    t.check("an empty card has nothing to bring back", !x.start(1));
    x.save();
    const std::string first = x.name();
    std::printf("made up a name: %s; said %s\n", first.c_str(), s.said.c_str());
    t.check("saved under a made-up name", first.size() >= 5 && s.said == "SAVED: " + first && card_contents(at(first.c_str())) && !x.changed());
    const State kept = s.now;
    s.now.global[kMaster] = 12;
    x.update(5000, 0);
    t.check("the volume is no change", !x.changed());
    s.now.track[2].v[kPitch] ^= 1;
    s.scenes[4] = s.now; s.stored = 1 << 4; s.at = 4;
    const State later = s.now;
    x.update(20000, 19000);
    t.check("changed, and hands not yet still", x.changed() && x.kept() == 1);
    x.update(24000, 19000);
    t.check("then a copy is kept", x.kept() == 2);

    // Switched off and on.
    static Set s2;
    static Files y(s2);
    t.check("brought back", y.start(2) && same(s2.now, later) && s2.stored == 16 && same(s2.scenes[4], later) && s2.at == 4);
    t.check("with its name, and unsaved changes", first == y.name() && y.changed());

    // SAVE AS another, then LOAD the first, then undo.
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_OK, ENAGA_KEY_RIGHT});
    x.turn(1);
    press({ENAGA_KEY_OK});
    const std::string second = x.name();
    t.check("saved as another", !x.active() && second != first && card_contents(at(second.c_str())) && card_contents(at(first.c_str())));
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK, first < second ? ENAGA_KEY_UP : ENAGA_KEY_DOWN, ENAGA_KEY_OK});
    t.check("the first loaded", first == x.name() && !x.active() && s.stored == 0 && s.now.track[2].v[kPitch] == kept.track[2].v[kPitch]);
    t.check("not marked as changed", !x.changed());
    t.check("undone", x.undo() && second == x.name() && same(s.now, later) && s.stored == 16 && !x.changed());
    t.check("once", !x.undo());

    // Over another's name it asks.
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_OK});
    for (int i = 0; i < 8; i++) {                       // spells the first's name
        const char want = i < int(first.size()) ? first[size_t(i)] : ' ';
        const char *all = enaga::ui::TextEntry::characters;
        const char had = i < int(second.size()) ? second[size_t(i)] : ' ';
        x.turn(int(std::strchr(all, want) - std::strchr(all, had)));
        press({ENAGA_KEY_RIGHT});
    }
    const auto before = card_contents(at(first.c_str()));
    press({ENAGA_KEY_OK});
    t.check("asks", x.active() && second == x.name() && card_contents(at(first.c_str())) == before);
    press({ENAGA_KEY_OK});
    t.check("and replaces", !x.active() && first == x.name() && card_contents(at(first.c_str())) != before);

    // DELETE asks too; NEW SET can be undone.
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK, ENAGA_KEY_OK, ENAGA_KEY_CLR, ENAGA_KEY_CLR, ENAGA_KEY_CLR});
    t.check("CLR keeps it", !x.active() && card_contents(at(first.c_str())) && card_contents(at(second.c_str())));
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK, first < second ? ENAGA_KEY_DOWN : ENAGA_KEY_UP, ENAGA_KEY_OK, ENAGA_KEY_OK});
    t.check("deleted", !card_contents(at(second.c_str())) && card_contents(at(first.c_str())));
    x.close();
    const State mine = s.now;
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK});
    t.check("a new set", s.news == 1 && !x.name()[0] && s.stored == 0 && !same(s.now, mine));
    t.check("and back", x.undo() && same(s.now, mine) && first == x.name());

    // Trouble.
    s.now.track[0].v[kLevel] ^= 1;
    fail_card(ENAGA_FILE_FULL);
    x.save();
    t.check("a full card: it says so, and still counts as changed", x.changed() && s.said != "SAVED: " + first);
    std::printf("full: %s\n", s.said.c_str());
    fail_card(0);
    x.save();
    t.check("then it fits", !x.changed());
    card_file(at("BROKEN"), {'T', 'R', 'N', 'S', 1, 0, 9, 9, 9, 9, 9, 9, 9, 9});
    const State still = s.now;
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK});
    for (int i = 0; i < 9; i++) x.turn(-1);
    if (std::string("BROKEN") > first) x.turn(1);
    press({ENAGA_KEY_OK});
    t.check("a broken file changes nothing", s.said == "NOT A PROJECT" && same(s.now, still) && first == x.name());
    x.close();
    card_file(at("AUTOSAVE"), {1, 2, 3});
    static Set s3;
    static Files z(s3);
    t.check("a broken copy is set aside, not written over", !z.start(3) && card_contents(at("AUTOSAVE.OLD")) && s3.said == "LAST SET UNREADABLE");
    x.open();
    press({ENAGA_KEY_DOWN, ENAGA_KEY_DOWN, ENAGA_KEY_OK});
    remove_card();
    press({ENAGA_KEY_OK});
    t.check("pulled out while choosing", same(s.now, still));
    static uint8_t pixels[128 * 128];
    enaga::Canvas c(pixels);
    x.draw(c);
    return t.finish();
}
