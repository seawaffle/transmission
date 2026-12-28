#include "files.hpp"

#include <enaga/string.h>

#include "draw.hpp"

namespace machines {

using namespace enaga;
using ui::Line;

namespace {
constexpr char kEnd[] = ".TRN", kCopy[] = "AUTOSAVE";
void put(char *to, const char *from) { int i = 0; for (; from[i] && i < Project::kName; i++) to[i] = from[i]; to[i] = 0; }
}

const char *Files::path(const char *name) {
    int n = 0;
    auto add = [&](const char *s) { while (*s && n < int(sizeof path_) - 1) path_[n++] = *s++; };
    add(files::data_folder()); add("/"); add(name); add(kEnd);
    path_[n] = 0;
    return path_;
}

uint32_t Files::pack(bool named) {
    holder_.give(work_);
    put(work_.name, named ? name_ : "");
    return work_.write(bytes_, sizeof bytes_);
}

uint32_t Files::tell(Project &p) {
    memset(p.name, 0, sizeof p.name);
    p.now.global[kMaster] = 0;
    for (State &s : p.scenes) s.global[kMaster] = 0;
    return sum(bytes_, p.write(bytes_, sizeof bytes_));
}

void Files::look() {
    mark_ = sum(bytes_, pack(false));
    same_ = tell(work_);
    changed_ = !name_[0] || same_ != saved_;
}

bool Files::start(uint32_t seed) {
    dice_ = Rng(seed);
    const int32_t n = files::read_all(path(kCopy), bytes_, sizeof bytes_);
    if (n < 0) return false;
    const Project::Result r = work_.read(bytes_, uint32_t(n));
    if (r != Project::kGood) {
        // Not to be written over: whoever made it may want it back.
        char old[80];
        memcpy(old, path_, sizeof old);
        path("AUTOSAVE.OLD");
        files::remove(path_);
        files::rename(old, path_);
        holder_.say(r == Project::kNewer ? "KEPT BY A NEWER ONE" : "LAST SET UNREADABLE");
        return false;
    }
    holder_.take(work_);
    put(name_, work_.name);
    look();
    kept_ = mark_;
    // Whether it had been saved since: only its own file knows.
    if (name_[0]) {
        const int32_t m = files::read_all(path(name_), bytes_, sizeof bytes_);
        saved_ = m > 0 && work_.read(bytes_, uint32_t(m)) == Project::kGood ? tell(work_) : ~same_;
        changed_ = saved_ != same_;
    }
    return true;
}

// A quarter of a minute apart at least, once the hands are still; every minute whatever they do.
void Files::update(uint32_t now, uint32_t touched) {
    if (now - looked_ms_ < 1000) return;
    looked_ms_ = now;
    look();
    if (mark_ == kept_) return;
    const uint32_t since = now - kept_ms_;
    if ((since > 15000 && now - touched > 3000) || since > 60000) { keep(); kept_ms_ = now; }
}

void Files::keep() {
    look();
    if (mark_ == kept_) return;
    const uint32_t n = pack(true);
    if (n && files::save(path(kCopy), bytes_, n) == ENAGA_FILE_OK) { kept_ = mark_; kept_count_++; }
}

int32_t Files::write(const char *name) {
    char had[Project::kName + 1];
    put(had, name_);
    put(name_, name);
    const uint32_t n = pack(true);
    const int32_t r = n ? files::save(path(name), bytes_, n) : int32_t(ENAGA_FILE_TOO_BIG);
    if (r != ENAGA_FILE_OK) { put(name_, had); look(); holder_.say(files::error_name(r)); return r; }
    look();
    saved_ = same_;
    changed_ = false;
    kept_ = ~mark_;                                     // so that the copy learns the name
    keep();
    holder_.say(Line("SAVED: ").add(name_));
    return r;
}

bool Files::exists(const char *name) { files::Info i; return files::info(path(name), i) == ENAGA_FILE_OK; }

void Files::invent(char *out) {
    static const char hard[] = "BDGKLMNPRST", soft[] = "AEIOU";
    for (int tries = 0; tries < 50; tries++) {
        for (int i = 0; i < 6; i++) out[i] = i & 1 ? soft[dice_.below(5)] : hard[dice_.below(11)];
        if (dice_.unit() < .6f) { out[5] = 0; out[4] = "NGMRKS"[dice_.below(6)]; }
        out[6] = 0;
        if (!exists(out)) return;
    }
}

void Files::save() {
    char name[Project::kName + 1];
    if (name_[0]) put(name, name_); else invent(name);
    write(name);
}

void Files::save_as(const char *name) {
    int n = 0;
    while (*name == ' ') name++;
    for (; name[n] && n < Project::kName; n++) asked_[n] = name[n];
    asked_[n] = 0;
    if (!n) { close(); return; }
    if (!strcmp(asked_, kCopy)) { holder_.say("THAT NAME IS TAKEN"); return; }
    if (strcmp(asked_, name_) && exists(asked_)) { page_ = kReplace; return; }
    close();
    write(asked_);
}

void Files::leave() {
    holder_.give(before_);
    put(before_.name, name_);
    before_saved_ = saved_;
    can_undo_ = true;
}

void Files::load(const char *name) {
    const int32_t n = files::read_all(path(name), bytes_, sizeof bytes_);
    if (n < 0) { holder_.say(files::error_name(n)); return; }
    const Project::Result r = work_.read(bytes_, uint32_t(n));
    if (r != Project::kGood) { holder_.say(r == Project::kNewer ? "FROM A NEWER VERSION" : "NOT A PROJECT"); return; }
    leave();
    holder_.take(work_);
    put(name_, name);                                   // the file's, if it was renamed on a computer
    look();
    saved_ = same_;
    changed_ = false;
    close();
    holder_.say(Line("LOADED: ").add(name_));
}

bool Files::undo() {
    if (!can_undo_) return false;
    can_undo_ = false;
    holder_.take(before_);
    put(name_, before_.name);
    saved_ = before_saved_;
    look();
    return true;
}

void Files::remove(const char *name) {
    const int32_t r = files::remove(path(name));
    if (r == ENAGA_FILE_OK) { holder_.say(Line(name).add(" DELETED")); if (!strcmp(name, name_)) { name_[0] = 0; look(); } }
    else holder_.say(files::error_name(r));
}

void Files::list(Page page) {
    page_ = page;
    at_ = 0;
    if (listing_) return;                               // the one under way will do
    count_ = 0;
    error_ = 0;
    const int32_t r = files::list<&Files::entry, &Files::listed>(files::data_folder(), this);
    listing_ = r == ENAGA_FILE_OK;
    if (!listing_) error_ = r;
}

void Files::entry(const files::Info &info) {
    const char *s = info.name;
    int n = 0;
    while (s[n]) n++;
    if (info.flags & ENAGA_FILE_FOLDER || n < 5 || n - 4 > Project::kName || count_ == kMost) return;
    char name[Project::kName + 1], end[5];
    auto upper = [](char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; };
    for (int i = 0; i < n - 4; i++) name[i] = upper(s[i]);
    name[n - 4] = 0;
    for (int i = 0; i < 5; i++) end[i] = upper(s[n - 4 + i]);
    if (strcmp(end, kEnd) || !strcmp(name, kCopy)) return;
    int at = count_++;                                  // in its place by name
    for (; at > 0 && strcmp(names_[at - 1], name) > 0; at--) memcpy(names_[at], names_[at - 1], sizeof name);
    memcpy(names_[at], name, sizeof name);
}

void Files::listed(int32_t result) {
    listing_ = false;
    error_ = result < 0 && result != ENAGA_FILE_NOT_FOUND ? result : 0;
    for (int i = 0; i < count_; i++) if (!strcmp(names_[i], name_)) at_ = i;
}

bool Files::key(int key) {
    if (page_ == kNameIt) {
        const ui::Action a = entry_.key(key, true);
        if (a == ui::Action::chosen) { save_as(entry_.text()); if (page_ == kNameIt) entry_.open("", asked_, Project::kName); }
        else if (a == ui::Action::no) page_ = kMenu;
        return key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_OK || key == ENAGA_KEY_CLR;
    }
    switch (key) {
    case ENAGA_KEY_UP: turn(-1); return true;
    case ENAGA_KEY_DOWN: turn(1); return true;
    case ENAGA_KEY_CLR: if (page_ == kMenu) close(); else if (page_ == kReplace) { page_ = kNameIt; entry_.open("", asked_, Project::kName); } else page_ = page_ == kSure ? kDelete : kMenu; return true;
    case ENAGA_KEY_OK: break;
    default: return key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT;
    }
    switch (page_) {
    case kMenu:
        switch (at_) {
        case 0: close(); save(); break;
        case 1: { char name[Project::kName + 1]; if (name_[0]) put(name, name_); else invent(name); entry_.open("", name, Project::kName); page_ = kNameIt; break; }
        case 2: list(kLoad); break;
        case 3: leave(); holder_.fresh(); name_[0] = 0; look(); close(); holder_.say("A NEW SET"); break;
        case 4: list(kDelete); break;
        default: close(); holder_.bench();
        }
        break;
    case kLoad: if (!listing_ && at_ < count_) load(names_[at_]); break;
    case kDelete: if (!listing_ && at_ < count_) { put(asked_, names_[at_]); page_ = kSure; } break;
    case kReplace: close(); write(asked_); break;
    case kSure: remove(asked_); list(kDelete); break;
    default: break;
    }
    return true;
}

void Files::turn(int delta) {
    if (page_ == kNameIt) { entry_.encoder(4, delta); return; }
    if (page_ == kReplace || page_ == kSure) return;
    const int n = rows();
    at_ += delta;
    at_ = at_ >= n ? n - 1 : at_;
    at_ = at_ < 0 ? 0 : at_;
}

void Files::draw(Canvas &c) const {
    static const char *const titles[] = {"", "FILES", "LOAD", "DELETE", "SAVE AS", "SAVE AS", "DELETE"};
    static const char *const items[] = {"SAVE", "SAVE AS", "LOAD", "NEW SET", "DELETE", "BENCH"};
    c.clear(0);
    over_text(c, 2, 3, titles[page_], 1);
    const Line name(name_[0] ? name_ : "NO NAME YET");
    over(c, 126 - tiny_width(name), 3, name, false, 3, 10);
    c.rect(0, 14, 128, 1, 5);
    const char *foot = "OK: CHOOSE   CLR: BACK";
    if (page_ == kNameIt || page_ == kReplace || page_ == kSure) {
        char shown[Project::kName + 1] = {};
        if (page_ == kNameIt) { ui::TextEntry copy = entry_; put(shown, copy.text()); } else put(shown, asked_);
        for (int i = 0; i < Project::kName; i++) {
            const int x = 5 + i * 15;
            const bool here = page_ == kNameIt && i == entry_.cursor();
            if (here) c.rect(x - 1, 38, 14, 20, 15);
            char one[2] = {i < int(sizeof shown) && shown[i] ? shown[i] : ' ', 0};
            for (int k = 0; k < i; k++) if (!shown[k]) one[0] = ' ';
            over_text(c, x + 1, 41, one, 2);
            c.rect(x, 60, 12, 1, here ? 15 : 5);
        }
        if (page_ == kNameIt) { tiny(c, 2, 76, "LEFT RIGHT: MOVE", 8); tiny(c, 2, 85, "VALUE: LETTER", 8); foot = "OK: SAVE     CLR: BACK"; }
        else { over_text(c, 2, 76, page_ == kReplace ? "ALREADY THERE" : "GONE FOR GOOD?", 1); foot = page_ == kReplace ? "OK: REPLACE  CLR: BACK" : "OK: DELETE   CLR: KEEP"; }
    } else {
        const int n = rows(), top = at_ < kRows - 1 || n <= kRows ? 0 : at_ + 1 < n ? at_ - kRows + 2 : n - kRows;
        for (int i = top; i < n && i < top + kRows; i++) {
            const int y = 20 + (i - top) * 10;
            const char *text = page_ == kMenu ? items[i] : names_[i];
            if (i == at_) c.rect(0, y - 1, 128, 10, 15);
            over_text(c, 4, y, text, 1);
            if (page_ != kMenu && !strcmp(text, name_)) tiny(c, 92, y + 2, "IN HAND", i == at_ ? 3 : 7);
        }
        if (page_ != kMenu) {
            if (listing_) tiny(c, 4, 24, "READING THE CARD", 8);
            else if (error_) tiny(c, 4, 24, files::error_name(error_), 10);
            else if (!n) tiny(c, 4, 24, "NOTHING SAVED YET", 8);
            else tiny(c, 118 - 4 * (n > 99) - 4 * (n > 9), 113, Line().number(n), 7);
        }
    }
    tiny(c, 2, 121, foot, 8);
}

}  // namespace machines
