// Projects on the card: saving, loading, the menu for it, and the copy kept by itself. Main context.
#pragma once

#include <enaga/app.hpp>
#include <enaga/files.hpp>
#include <enaga/ui.hpp>

#include "project.hpp"

namespace machines {

class Files {
public:
    // Whoever holds the set: gives it as it is, and takes another.
    struct Holder {
        virtual void give(Project &p) const = 0;        // all but the name
        virtual void take(const Project &p) = 0;
        virtual void fresh() = 0;                       // a new set, with no scenes
        virtual void say(const char *text) = 0;
        virtual void bench() {}                         // BENCH was chosen
    };
    explicit Files(Holder &holder) : holder_(holder) {}

    bool start(uint32_t seed);                          // brings back what was there last. False: there was nothing
    void stop() { keep(); }
    void update(uint32_t now, uint32_t touched);        // keeps a copy when the hands have been still for a moment
    void save();                                        // under its name; the first time, one it makes up
    bool undo();                                        // the last load, or new set. False: there is none

    void open() { page_ = kMenu; at_ = 0; }
    void close() { page_ = kClosed; }
    bool active() const { return page_ != kClosed; }
    bool key(int key);                                  // while it is open it has the keys and VALUE. False: not for it
    void turn(int delta);
    void draw(enaga::Canvas &c) const;

    const char *name() const { return name_; }
    bool changed() const { return changed_; }           // since it was last saved under its name
    uint32_t mark() const { return mark_; }             // a number that differs when the set does
    uint32_t kept() const { return kept_count_; }
private:
    enum Page { kClosed, kMenu, kLoad, kDelete, kNameIt, kReplace, kSure };
    static constexpr int kMost = 128, kRows = 9;
    const char *path(const char *name);
    uint32_t pack(bool named);                          // the set as it is into bytes_
    uint32_t tell(Project &p);                          // the set apart from its name and the volume, as a number
    void look();
    void keep();
    int32_t write(const char *name);
    void save_as(const char *name);
    void load(const char *name);
    void remove(const char *name);
    void list(Page page);
    void entry(const enaga::files::Info &info);
    void listed(int32_t result);
    void invent(char *out);                             // a name nobody has used
    bool exists(const char *name);
    void leave();                                       // the set in hand is about to go: remembered for undo()
    int rows() const { return page_ == kMenu ? 6 : count_; }

    Holder &holder_;
    Page page_ = kClosed;
    int at_ = 0, count_ = 0;
    bool listing_ = false, changed_ = true, can_undo_ = false;
    int32_t error_ = 0;
    char name_[Project::kName + 1] = {}, asked_[Project::kName + 1] = {}, names_[kMost][Project::kName + 1];
    enaga::ui::TextEntry entry_;
    Rng dice_{1};
    uint32_t mark_ = 0, same_ = 0, saved_ = 0, before_saved_ = 0, kept_ = 0, looked_ms_ = 0, kept_ms_ = 0, kept_count_ = 0;
    Project work_, before_;
    uint8_t bytes_[Project::kMaxBytes];
    char path_[80];
};

}  // namespace machines
