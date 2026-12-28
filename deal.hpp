// The dice. Rolled one by one, eight random tracks average out to the same sound every time. So the set is dealt like
// cards: bodies, registers, lengths, manners and frames go round without repeats, and the set as a whole gets a
// character first (how high, how wide apart, how busy, how many lead) and a form: who plays when.
#pragma once

#include "params.hpp"

namespace machines {

void deal(State &s, Rng &g);                            // all eight, and the tuning
void deal_track(State &s, int track, Rng &g);           // one, away from what the others have
void deal_page(State &s, int track, int first, int count, Rng &g);     // these parameters only
// A sibling: the same machine in one respect changed, NEAR away. Which one is returned, as a word. Its pattern stays.
const char *deal_near(State &s, int track, Rng &g);

}  // namespace machines
