# Engine: how it works, and the traps

## From strike to sound

    settings -> machine -> copy                       in the background, once per change
                            |
    strike -> touch -> offers -> shared budget -> rebuild -> limiter      live, in the audio callback

1. **Machine** (`machine.cpp`). A body is a list of 5 to 25 pitches. Each pitch is a stream of short grains, one a cycle. At full speed they
   fuse into a ring. As the machine slows they come apart into ticks. Rendered at the root of the pitch's octave, 0.12 to 5 s long.
2. **Copy** (`copy.cpp`). The sound goes through an MDCT, the transform behind MP3, in frames of 128 to 2,048 samples. Each frame keeps only its
   KEEP loudest numbers, coarsely rounded. Frames are held longer as the machine slows (STICK), so the crumble happens in the codec
   too. DAMAGE is applied here. A held frame's pitches snap to multiples of the frame rate, 93.75 Hz at 512 samples, which gives unrelated
   tracks a common tuning.
3. **Touch** (`Link::feel`). Each strike bends those stored numbers: note, mallet, material, damping, striking place, pair, bend. One stored
   sound plays every note, so nothing is rendered per strike.
4. **Budget** (`Link::slot`). Every slot of 512 samples, 10.7 ms, all eight tracks offer their numbers. Strength = size x the ear's weighting x level x
   HUNGER x NEED x pad pressure x a short bonus for staying on. The strongest win until RATE is spent. A track that asks and gets nothing
   grows hungrier; a fed one calms down.
5. **Rebuild** (`Link::render`). The winners go through inverse transforms, spread over the slot's other seven audio blocks, and are overlap-added.
6. **Limiter** (`app.cpp`, `audio()`).

kbps shown = numbers per slot x 93.75 x 14 bits / 1000. RATE from 0 to 80 covers 2 to 20 kbps, where it sounds best. The rest opens up to everything.

LOSS keeps the last 64 slots and loops the last 32, each pass with fewer, rounder, more displaced numbers. The other held effects are a few
lines each in `Link::slot`, except DRAIN, which is in `Player::sequence`, and STALL, which is `Player::stall` and works on what comes out.

## SPACE (`space.cpp`)

Three delays, each fed by all three through a Householder matrix: itself, less two thirds of the sum. With equal lengths that is an echo. RATIO sets the second and third apart, by up to 1.6 and
2.6 octaves, and it closes up into a room.

- **It lives in the codec's own numbers,** 512 a slot. Delaying an MDCT by whole slots is exact, so the network is only additions. One forward transform hears what the machines got through,
  and two inverse ones speak.
- **It comes before the link.** Its two sides are offers like any track's (`Link::slot`, track numbers 8 and 9). `Space::push` turns MIX into how hard they compete.
- **The work is spread** over blocks 1, 3, 5 and 7 of the slot, so the worst block is no worse than without it. From hearing to sounding takes five slots, and `kLate` takes the outputs that much early.
- **HOLD** never dies away. `tame_` keeps it from growing, however long it is fed.
- Now and then a delay slips by a slot, unless RATIO is at ECHO.
- With MIX at 0 it does nothing at all, and the output is the same to the last bit. SPACE isn't stored in scenes, but is in projects. One saved before SPACE existed opens with MIX at 0.

### Its page (`sheets.cpp`)

Three sheets of lines printed one over another, white, grey and dark grey, one a delay.

- Every two slots, each delay's newest numbers become one column of 47 bands: how much there is, and how far that is from what the band has been lately, which bends the lines. A column is made once and then only moves.
- A sheet is shifted by its delay's length, so what lines up at ECHO slips as RATIO parts them. It also tilts, by the same measure.
- **Dirt is in the ink, not on it.** One woven grain moves with each sheet, frays the lines' edges and wears streaks through them, more where SPACE got less of the link. Some rows drag.
- What was there before SPACE was off, or the page away, is wiped. Otherwise old lines come back for a moment.
- About 5 ms a frame, the dearest page. The first version made every column again every frame and took 13.


## COPY's page (`kept.cpp`)

A sound and what its copy made of it. Fine grey lines are what it was, black is what was kept, hatched ink is what the copy put where there was nothing.

- `Outline` is what it was: 96 moments of 108 bands, taken in `Player::make` before the copy, about 10 KB each and one for each of the 16 copies.
  It takes about 35 ms of the 470 that an average sound takes to make.
- The page gives pitches more room where there is more sound, so it is never mostly empty. That layout comes from the outline, so it holds still while a copy's settings change.
- A number is hatched if the outline has nothing near it, a little way round in pitch and time. A careful copy has next to none.
- It is printed once for each new copy (`Copy::id`), up to 6 ms, across the old one; after that it costs 0.2 ms a frame.

## NEED's page (`press.cpp`)

The track in black, everybody else as lines closing in on it.

- **The band is how much the track got,** not its part of the link: with the rate wide open every part is small and every track full. `Column.share` times the rate gives it.
- The lines are parts of the link: the other tracks by turns above and below, SPACE from both sides.
- A clean hairline is a track at rest. Ragged scraps are one that asks and gets nothing.
- `follow` runs every frame, on any page, and keeps all eight. So the page opens full, and changing the track shows the same seconds from its side.
- The wear is `grain.cpp`, shared with SPACE's page. It is worst where the band is thinnest and where it is widest.

## Dealing (`deal.cpp`)

Randomizing deals cards instead of rolling each setting alone, so eight tracks can't all come out alike.

- A set first gets a **character**: register, pace, length, softness, coarseness, how many lead, how much silence.
- Register, length, material, body, way of falling apart and frame size are then shuffled across the tracks. The wire body of the 0:56 hit
  is always somewhere in the set.
- The set takes a **form** from a deck of seven, so all come round before one repeats. `fit` bends each track to it. What a form leaves out of the patterns is in
  `Player::absent` (CASCADE, ISLANDS, FAULT) and `Player::laid_out` (FAULT's stutters and jumps). In INTERLOCK and DUET, one leader plays exactly where the other doesn't.
- A set is a **family**: three to seven kinds of body, the first of them most, three kinds of works and three of damage. Before, every set held nearly all nine bodies and so the same instruments.
- At most three machines a set are **deep** (under 140 Hz). The rest go up an octave or two. A pile of low ones is one rumble, and those sets were most of the near-repeats.
- Forty sets are drawn. The one least like the last fourteen dealt wins, by `Signature`. A new setting that changes tone or density belongs in `sign`.
- OK (anywhere but PROJECT) deals one track, as unlike the other seven as a dozen tries allow. With its pad held it makes a **sibling**: one of five ways, never the same twice running.
- **Locked tracks** (`TrackState::locked`) are put back into each of the forty sets before it is judged, with the tuning they were made in, so the set chosen is the best one around them. Their trick counts as one of the two a set may have.
  With nothing locked the dice fall just as before. The lock is the pad's and not the track's: `Player::cross`, scenes and CLR leave it alone (`App::swap`), and `State::lock` is the only way to set it.
  A form also decides, as it plays, when tracks are left out (CASCADE, ISLANDS, FAULT). So a locked track carries the form and plot it was locked in, and goes by those (`State::form_of`).
- **Two seeds a track.** `seed` is the machine's body and picture. `tune` is the pattern's melody and rests. Changing a sound never changes the music.

**Measuring variety: beware.** `SETS=42 SEED=7 ./build/host-test/deal`, then `python3 tools/variety.py`, both from the top of the repository. That yardstick is noisy. The same code, with nothing changed but
how its dice fall, scored anywhere from 19 to 44 near-repeats in 336 sets. So use at least eight seeds, and disturb the dice too (an extra `g.next()` in `deal_once`) before believing a difference. It also hears tone but
hardly hears phrasing. `HITS=1` writes single hits instead of sets. What stood up: single hits that are near-twins fell from 23 to 13 of 336 with the works and new damage. Silence went
from 3 % to 13 % of the time with forms. Whole sets measure about the same as before. The ear outranks all of it.

A test program writes where it was **built**, not where it runs. To compare two versions, build each in its own folder.

## DEAL's page (`poster.cpp`)

The form's name, broken into two or three lines that fill 128 x 91, then upset the way the form is. `Crop::at` says whether there is ink at a place, from the form and the set's `plot`; nothing is stored but the page itself.

- Eight bands of 11 or 12 rows, one a track. A band is printed again only when its track's form or plot changes, so at rest the page costs a copy with wear: 1.2 ms.
- A locked band isn't printed again until another track is there (`Band::track`), so its strip of the old word stays. The white tab is drawn over the page.
- One band is printed a frame. All eight at once held the screen up for 15 ms.
- A new band is pulled in 12 columns a frame, from the left and the right by turns.
- The plot moves the crop, the teeth, the cuts and the channels, and may turn the page black on white. The enlargement stops at 1.28, or the word can't be made out.

## SCENES' page (`crowd.cpp`)

Four columns and four rows whose widths follow how many tracks are in each: .12 and one a track, over a least of 13 columns and 10 rows (numbers can't be read below that). The cuts go 22 % of the way to where
they should be every frame, so a crossing takes about half a second to settle. The numbers are the app's 3 x 5 lettering stretched to their boxes. Strips are eighths of a number's height. It is all drawn again every frame: 2.3 ms.

## MIXER's page (`columns.cpp`)

What a track gets is its part of each slot times the rate, averaged over 0.4 s of the slots in which it was asking. At rest it stays as it was. Each doubling is an even step: 0.1 numbers a slot leaves about a third of the
ink, 4 all of it. In the test, 39 % is left at 2 kbps, 71 % at 8.9 and 97 % wide open. A strike moves the column to another part of the grain. A frame costs 0.4 ms.

## PROJECT's page (`plate.cpp`)

The name on two lines (one up to three letters; a file's is eight at most), printed into a 128 x 79 buffer only when it or SWING changes. The buffer marks the letters' edges, which are all that shows before the first save.
At SWING 100 the strips are 12 and 4 wide where the steps are 4 to 2: a little more than the truth, so that it shows. A frame costs 1 ms.

## Drifting between scenes (`wander.cpp`)

- `Wander` knows where each track is, where it is going, and the sets dealt for blank scenes. A set lives from the moment the first track sets out for it until nobody is there or on the way.
- **A blank scene deals a set, not a track.** Eight machines of a set belong together: a family, a tuning, a form. Tracks that each rolled for themselves would soon be eight strangers.
- `Player::prepare` makes the coming sound in the background, into the track's spare copy, while the old one plays. The audio then swaps settings and sound in one go (`Player::cross`), when the loop comes round
  or at the next fourth bar line. What the hands change is made first, and cancels a crossing of that track.
- The set's form, plot and scale come over when a scene has more tracks than the one they are from.
- On arrival the undo steps get the new track too. So CLR takes back what the hands did, never where a track has gone.
- Dealing a set takes about 5 ms, in the main context.
- Where the tracks are isn't saved. A loaded project has them all in the scene it was in, or in some blank one.

## TRICK (`Link::pieces`, `Copy::take_apart`, `disc.cpp`)

- `Copy::take_apart` runs as a sound is made: its eight strongest pitches to the ear, and the bins that belong to each. With fewer it goes round again an octave up.
- A strike's own count of frames, `frame`, goes on past the copy's end; `Link::within` says where in the copy that is. Everything that reads the copy must ask it.
- SPILL and BLOOM build a frame out of eight pieces, each felt by itself (`Link::pieces`), so they cost more than a plain sound. All eight tracks in SPILL peak at 38 % with RATE at 20 kbps, and at 86 % in BENCH's MAX; in MAX without tricks it is 61. A deal never has more than two.
- A strike during a run or an opening is dropped, unless a hand made it.
- **HANG would never end.** `Player::audio` lets it go when the set stops, the track is muted or held by DRAIN, TYPE changes, or four seconds after a hand's strike in a stopped set. Any new way to silence a track must do the same.
- With every TYPE at OFF the sound is bit for bit what it was before.

## Modulators (`mods.cpp`, `Player::make_ways`, `ribbon.cpp`)

- `Mods::step` runs once a block, on a clock of its own that goes on while stopped, so that playing by hand is moved too. All shapes but STARVE are worked out from the clock alone, so any moment before or after now can be too: the page needs no memory of them.
- `Mods::now` is a setting as it is moved. The sequencer and a strike ask it. What moves while a sound rings goes to `Link::Sway`, applied to the numbers in `feel`.
- **The other ways.** `target()` in the sound (`rendered`) means `kWays` more copies: one modulator is sampled at four places along itself, two at two each. `Voice` holds the sound and its ways; `which` lets ones that come out alike share a copy.
  They are made after every track's own sound and first picture, a round for each track in turn, and dropped if the track changes. `nearest_way` chooses at the strike. A way is never swapped under a ringing sound.
- With no modulators the output is the same to the last bit as before there were any.
- TO's numbers index `kTargetParams`, which is only ever added to, or saved sets would move other settings.
- Two or three modulated tracks took the average load from about 10 to 11.5 %. The page costs 0.5 ms a frame.

## RATE's wandering (`roam.cpp`)

`Roam::at` gives RATE from where the hand left it: smooth chance from two layers, a new place every 75 and 31 s, coming in over a minute. `Player::rate` is what the link and the pages use; `state.global[kRate]` stays the hand's, so nothing
counts as changed. `App::stay` brings the two together before a hand moves the knob.

## Recording (`tape.cpp`)

- `Tape::hear` writes every block into a ring in memory, 24-bit stereo, 87 s long (25 MB), and notes where bars begin. That is all the audio does for it. Recording or not costs it the same.
- A recording is a place in the ring where it starts. `Tape::update`, in the main context, hands frames from there to Enaga's WAV writer, first catching up and then staying 10 ms behind, so that the end can still be faded.
- It ends on the first bar line after it was asked to. If playing stops, it goes on until a quarter of a second of silence. The end is known only once it has passed, which staying behind also allows for.
- So a card that stands still loses nothing for half a minute. The emulator caught up with 15 s of sound in half a second, but its card is quicker than any real one: at the 2.5 MB/s Enaga measured on a unit, it should be about two.
- Silence isn't kept: after two seconds of it with nothing playing the ring stops. Pressing F5 again, or a strike after such a silence, begins anew.
- **Don't wait for the stream to be empty.** Enaga writes pieces of 32 KiB and leaves the last, smaller one for `close()`. Tests on a computer don't show this; `tools/recording.py` does.
- A bar line is where the sequencer is. What it starts is heard about 20 ms later, as always, so a file begins with that much of what was sounding before.

## Works and damage (`params.cpp`, `copy.cpp`, `Link::borrow`)

- **Works** (`TrackState::works`) are how a machine is made inside, heard as it comes apart: DRIPS, SPRAY, CATCHES, GROANS, PURRS, or plain. They are dealt, saved and named on the MACHINE page, but there's
  no knob. The codec would smooth them away, so the dealer sets STICK and KEEP to suit.
- **The growing damages** leave the strike exactly as it was and follow `Copy::apart`, how far the machine has fallen apart. SAG sinks its pitches, SHED loses them from the bottom, SPLIT opens
  each into two. These are done once, on the stored numbers, so they cost nothing to play.
- **BORROW** is live: bit by bit a machine's numbers take on pitches heard from the others in the last half second, and keep them until it is struck again. Alone, it does nothing.
- HOLES, SHUFL, REWND and SHIFT now spare the first 80 ms as well.

## Being passed over: MISS (`Link::slot`, `Link::suffer`)

A track that asks and gets nothing in a slot does what its MISS says. WAIT and RUSH don't advance the frame, so the machine on screen stands still too. They give up after 3 s.
BREAK drops the loudest pitch at the start of each interruption, ten at most. STEAL moves its loudest number to the winner's strongest pitch, as loud to the ear as what it had.
With room for everyone, all five are identical to the last bit, and `tests/miss.cpp` holds that.
Measured with everyone on WAIT, the level's shape had a correlation with SKIP's of 0.87 at RATE's default and 0.62 at 3 kbps: RATE changes the timing, not only the quality.

## Pictures (`mesh.cpp`, `picture.cpp`, `draw.cpp`)

1. **Shape.** Each machine is a set of parts swept round an axle: blades, plates, hoops, a rod. Its settings and seed decide them. Each part is a grid of
   points drawn as triangles into a buffer of depths and slopes. `Mesh::cut` drops the pixels that fall in slots, holes and windows.
2. **Ink.** Hard light, cut to two tones, with a contour wherever the surface breaks. `Easel::marks` scores fine lines round the axle
   before the cut, so they bend with the surface, move with it, and are lost with the rest of the picture.
3. **Store.** The strongest 900 block-transform numbers are kept. Drawing rebuilds from the strongest *n*, and *n* follows the data its sound is getting:
   the same trick as the sound, and the reason the two fall apart alike.
4. **Sixteen sides.** All eight machines are drawn from one side first, so there's something to see at once. Then the other sides are made, and a machine can turn
   once it has all sixteen. They cover only the part of a turn after which it looks the same (`Shape::period`), so motion is smooth.

**The sound turns the machine.** `Link::slot` adds up how far each has moved (`spun`) from the speed its sound was made with (`Copy::pace`), so a machine slows
as its sound crumbles. FREEZE stops it and REWIND takes it back, with no code of their own. `Player::turn` makes that into an angle: low machines slowly, high ones fast.

Until 23 December the shape was found by tracing rays through a solid, at about 600 ms a figure, and nothing turned. The new way costs about 34 ms.

## Files

| File | Job |
|---|---|
| `codec` | The MDCT |
| `machine` | Bodies, movement, grains, bounces |
| `loops.ti.c` | A grain's samples, in plain C for TI's compiler: see "For TI's compiler" |
| `copy` | Loudest numbers, stickiness, damage |
| `link` | Touch, budget, hunger, held effects, rebuild |
| `space` | SPACE: the echo that becomes a room |
| `sheets` | SPACE's page |
| `press` | NEED's page |
| `outline` | What a sound was before it was copied, for the screen |
| `kept` | COPY's page |
| `poster` | DEAL's page |
| `crowd` | SCENES' page |
| `columns` | MIXER's page |
| `plate` | PROJECT's page |
| `tape` | Recording, from eight bars ago |
| `mods`, `ribbon` | MOD: what the modulators do, and their page |
| `disc` | TRICK's page |
| `roam` | RATE's wandering |
| `four` | Four numbers worked out side by side, for `link` |
| `bench`, `clock` | BENCH: the unit's own load, case by case; the processor's counter |
| `grain` | The grain both are printed with |
| `params` | Every setting: name, range, display, and what it means to the engine. **Add or rename settings here** |
| `deal` | Randomizing, siblings |
| `wander` | DRIFT: tracks walking between the scenes |
| `player` | State, sequencer, the background worker |
| `mesh` | The machines' shapes, as surfaces |
| `picture` | Ink, tool marks, the sixteen sides, and their data loss |
| `draw` | Type, cycle diagram, share bars, trail, knobs |
| `project` | A project as bytes, and back |
| `files` | The card: saving, the menu, the copy kept by itself |
| `app` | Panel, pages, lights, limiter, scenes, undo |

## Projects (`project.cpp`, `files.cpp`)

- **Every setting has a number of its own in the file,** from `kTrackIds` and `kGlobalIds`. A new setting takes the next free number and never an old one's. The build stops until it has one.
  Old files then load with the new setting at its default. `tests/v1.trn` is a real file from version 1 and must always load: never rewrite it.
- Changing what an existing setting *means*, how `deal`'s seeds are used, or a body's shape changes how saved sets sound without any test failing. Add a setting instead.
- The format is at version 4. Version 2 added `tune`, `plot` and `form`, version 3 `works`, version 4 locked tracks: bit 1 of the mute byte, and then the form and plot the track goes by. `read_state` reads them all.
- Files end with a checksum. A copy that can't be read is renamed `AUTOSAVE.OLD.TRN`, never written over.
- The copy is written at most every 15 s, once the hands have been still for 3 s, or every minute regardless. Writing stalls the main loop, never the audio.
- Sounds and pictures aren't stored: they are made again from the settings and seeds.

## Threads

- **Audio** runs every 64 samples (1.33 ms, about 496,000 cycles) and must never wait or allocate.
- **Main** gets keys and draws. **The background worker** makes sounds first, then pictures, and gives way with `worker::yield()`.
- Each track has two copies. The worker fills the spare, then switches `current_`. `link.forget()` comes first, so audio never reads a copy
  being rewritten.
- Main writes the settings and audio reads them without a lock. Recalling a scene can mix old and new settings for one block.

## Traps already hit

- **One second is the limit.** Enaga stops an app whose main call takes longer. A long machine takes more than that to render, so
  `Render::work` goes a slice at a time. Keep any new slow work sliced.
- **Codec scratch memory is per instance.** Sharing it between audio and worker corrupted sound.
- **Bounces need short holds.** Long STICK swallowed the landings, so `plan()` caps it at 2 frames when BOUNCE is on.
- **A hard mallet must not add level.** MALLET tilts around a point 2.2 octaves up, and is clamped.
- **Which settings render again:** MACHINE, COPY and MOVE do; PITCH only across an octave; everything else is live. `rendered()` in `params.cpp` decides,
  and a new setting in the wrong group either stutters or does nothing.
- **Give big buffers their own `new`.** Slices of one block can fight over the unit's cache, and the emulator's load figure won't show it.
- **`g_` variables in `app.cpp`** are how the tools read load and progress. Renaming one breaks `drive.py`, `soak.py` or `film.py`.

## Tests

| Test | Holds |
|---|---|
| `codec` | The transform is exact, both ways, at every size |
| `touch` | Each strike setting does what it says |
| `deal` | Every set stays in range and sounds, every form comes up, LEAVE leaves, siblings keep the pattern; every held effect sounds |
| `picture` | Every body has something on every side, and its last side leads back to its first |
| `project` | A project comes back exactly; damage is refused; older and newer files load what they share; the whole menu, on a card that fills, fails or is pulled out |
| `miss` | Each MISS does what it says on a thin link, and they are alike when there's room |
| `damage` | The growing damages spare the strike and do what they say to the tail; every kind of works is heard |
| `space` | The echo comes when SIZE says, RATIO fills the gaps, DECAY is about true, HOLD holds and never blows up, MIX at 0 is nothing |
| `wander` | DRIFT: what a track becomes, when a blank scene is dealt and dealt again, crossings only at a loop's start or a fourth bar line, held and muted tracks stay |
| `kept` | COPY's page: the outline finds a tone, more kept is more black and less grey, a careful copy is hardly hatched, every new copy is printed |
| `mods` | The shapes keep time, STEPS on PITCH keep to the notes, all four ways are made and struck, everything TO reaches at both ends stays playable; what dealing gives |
| `trick` | SPILL, BLOOM and HANG last as long as they should, every way out of a HANG, CHANCE, DEPTH, and dealing them |
| `pads` | DRAIN and STALL let go on the beat, with nothing changed afterwards; FLOOD and STARVE go where they are aimed |
| `four` | Four at a time gives what one at a time gives, to the last bit |
| `loops` | A grain in four chains against the one loop it replaced: within -90 dB of the grain's level, -80 dB with EDGE |
| `same` | A fingerprint of the sound over 270 runs, to compare before and after work on speed |
| `bench` | BENCH: the figures add up, every case can be played, the file has them all, and the set in hand comes back, also when it is stopped or there is no card |
| `roam` | A minute still, then half to double, slowly; a hand stops it; not while stopped nor wide open |
| `tape` | A file starts and ends on a bar line, or rings out after a stop, and is what was heard to the last bit, even past the ring's length or a card that stands still; none is written over; no card and a full one |
| `plate` | PROJECT's page: hollow, solid or worn, the ink runs in at the first save, the light keeps time with SWING, every length of name fills it |
| `columns` | MIXER's page: as high as the level, less rate is less ink, a strike lifts its own, muted is hollow |
| `crowd` | SCENES' page: the scene they are in fills it, half the light goes with half the tracks, a strike moves its own strip, one on its way flickers ahead |
| `poster` | DEAL's page: every form fills it, no two deals alike, a band a frame, a track that crosses or strikes moves its own band alone, a locked one stays through a deal |
| `press` | NEED's page: a hairline at rest, wider with NEED and with the rate |
| `sheets` | SPACE's page: one ink at ECHO, three off it, nothing with MIX at 0, no old lines coming back |
| `listen` | Nothing much: it writes `listen.f32`, to be heard |
| `turn` | A strike turns its machine, slower and slower; FREEZE stops it, REWIND takes it back, silence leaves it |


## BENCH (`bench.cpp`)

PROJECT, OK, BENCH. The emulator charges nothing for waiting on memory, so only a unit's own figures count, and this is how to get them.

- **The cases.** MINE is the set in hand, with RATE where it had wandered to and nothing drifting; it is also what the pages are drawn from while they are timed.
  DEFLT is eight plain machines. BUSY strikes all of them every step with everything a strike can have, KEEP at its most and SPACE full. WIDE is that with RATE at the top.
  MODS is WIDE with both modulators on every track. MAX is MODS with every sound at FRAME 128, and FREEZE and STALL held.
- **Don't change a case.** Old figures then mean nothing. Add one instead, and raise the number in the file's first line.
- **MAX was searched for, not guessed,** on 25 December, before the changes below, and when PERFORM still had CUT and SWAP where DRAIN and STALL are now. With SWAP gone it holds FREEZE and STALL, and the file's first line says BENCH 2. Peak, mean and 99th percentile, from MODS (62, 23, 54 %): all seven effects held 43, 18, 32, since STARVE and CUT keep most of it out;
  SWAP 73, 23, 56; every FRAME 128 97, 28, 82; every FRAME 2048 97, 22, 90; FRAME 128 with SWAP and FREEZE 99, 31, 92.
- **It repeats.** Every case starts from the top with the same chance, so runs on the emulator came within .5 of each other at the peak, .1 on average and 2 at the 99th percentile. A change to the code of more than that shows.
- The sounds are made with the set stopped, and nothing is made in the background while it measures: the pictures stay the set in hand's own.
- The time the sounds take is counted in steps of a frame, 33 ms.
- `cycles()` stands still while the processor sleeps. It can time a piece of work, never the time between two.
- What was heard meanwhile is forgotten by the recorder, so a recording started afterwards doesn't reach back into it.

| 26 December | Peak | Mean | 99th percentile | Sounds made in | Other ways | Peak on the 25th |
|---|---|---|---|---|---|---|
| MINE, whatever set the emulator dealt | 40 % | 12 % | 26 % | 6.5 s | 0.4 s | 41 % |
| DEFLT | 27.7 % | 12.2 % | 25.3 % | 2.1 s | | 28 % |
| BUSY | 30.8 % | 16.5 % | 25.5 % | 2.2 s | | 37 % |
| WIDE | 33.5 % | 20.7 % | 28.1 % | | | 57 % |
| MODS | 37.2 % | 21.9 % | 30.4 % | | 1.9 s | 63 % |
| MAX, with SWAP and FREEZE | 60.5 % | 26.9 % | 54.3 % | 2.3 s | 1.6 s | 99 % |
| MAX of BENCH 2, with FREEZE and STALL | 61.2 % | 28.8 % | 54.8 % | 2.3 s | 1.6 s | |

The slowest page is SPACE, 30 ms the moment it is opened and 7 after that. All others stay under 10.

### Where the load comes from, and what was done about it

The peak is `Link::slot`, in the first block of every eight. BENCH found it at 99 %, and other sets reached 101. Three changes on 26 December left every sample as it was:

- **Working the numbers out** (`Link::feel`) was the most: 45 % of a block for 600 numbers. It now does four at once (`four.hpp`), and takes about 35.
- **Choosing the strongest** was 24 %: it looked at all 34 offers for each number. Now everything gets in unlooked-at when there is room for it, and otherwise the offers play a knockout. 2 to 11 %.
- **The transforms** keep out of that block, and mostly out of the ones where SPACE works (`Link::render`). With every sound at FRAME 2048 that was half the peak.

What is left at the top: every track at FRAME 128 with SWAP held is 60 % at full RATE and 67 to 71 % just under it, where everything is worked out and then still has to be chosen from. Every FRAME 2048 is 54 %.
Next, if a unit needs it, would be `feel` by TI's compiler (below), or half of it a block later.

**To change this code without changing the sound,** use `tests/same.cpp`: its "H" lines before and after must be alike. `tests/four.cpp` holds the four lanes to Enaga's own functions.

## The background gives way in pieces

While the worker runs, the main loop (keys, screen, lights) waits until it calls `worker::yield`. So no piece of its work may be long. Until 27 December a loose machine's 48 landings, and the breath, were each one piece: up to
38 ms between two looks at the keys, and a quick tap could be missed. `Render::work` now stops within both and goes on from there; the sound is the same to the last bit. Over nine deals the longest is 25 ms.
Anything new that is made in the background must stop as often.

## For TI's compiler (cl6x)

Only `loops.ti.c` is built by cl6x, with Enaga's block functions (`complex_fft`, `enaga_mix`, `enaga_add`, `enaga_clear`); GCC builds the rest. Enaga's `docs/api.md` says GCC pipelines no
loop that multiplies floats, and that the same loop is 2 to 10 times faster by cl6x. How to write one is there under "Writing inner loops for cl6x": plain C in a `*.ti.c` file, no branches inside.
A grain's loop and the playing code's were moved on 28 December. All figures are the emulator's.

**1. Making sounds: done for `grain`.** This is the wait after a deal, a remake or a modulator's other ways, so it is what a player would notice. Before:

| Function | Of the processor meanwhile | |
|---|---|---|
| **`grain`, `machine.cpp`** | **73 %** | One loop over a grain's samples. Four times faster would about halve the wait |
| `Outline::make` | 3 % | |
| `Mdct::forward`, `Mdct::dct4` | 4 % | Shared with playing, below |
| `Copy::make` | 1.5 % | |

`grain` carried its sine, cosine and fall from one sample to the next, which holds a pipeline to that chain's length: moved as it was, cl6x gave it 10 cycles a sample, and it stayed
exact. Now it goes in four chains, four samples apart (`loops.ti.c`), with a version for mono and two for EDGE instead of branches:

| | Cycles a sample, from `build_app.py --loops` |
|---|---|
| mono, stereo | 3, 4. Each chain's sine and cosine carry the fall, and the rise and taper are counted, which leaves six multiplications a sample |
| with EDGE | about 23 to 26: 3.5 for the chains, which fill 256 samples at a time, and 19 to 22 for the loop that puts them through the `tanh`. As one loop it was 38 to 41 |

**The same saved set and its six scenes (`tests/v1.trn`) were made in 3.2 s where they took 12.1 s,** on the emulator; start-up to all eight ready went from 3.45 s to 1.35 s. Built by GCC alone
the same took 8.2 s. `Outline::make` is the largest part of what is left.

**It is no longer the same to the last bit.** Four chains round differently: a grain is within -91 dB of the old loop at its worst (the longest grains), -89.5 dB with EDGE. So `tests/same.cpp` gave
new "H" lines on 28 December, and a saved set's copies can keep a different number here and there. Rendered through the link (`tools/listen.py`), the median second was 119 dB below the sound in difference,
levels stayed within 1 dB, and two passages of twenty-four came out as other takes of the same thing: a FAULT set and SPACE on HOLD, where small differences feed back.

**2. Playing: done on 28 December,** and every sample is as it was: `tests/same.cpp` gives the same "H" lines for all 270 runs. Each of these in `loops.ti.c` is the loop it replaced, with the same
arithmetic in the same order, and cl6x pipelines every one (`build_app.py --loops`; `--fp_reassoc=off` in `enaga-app.json` keeps it from reordering the sums):

| Was in | Now | |
|---|---|---|
| `Mdct::dct4`, `forward`, `inverse` | `trn_dct4_in`, `trn_dct4_out`, `trn_fold`, `trn_unfold` | 3 to 7 cycles a step |
| `Space::turn` | `trn_space_turn`, `trn_space_out` | A stretch of bins at a time, so that what changes at bins 0, 2 and every 32nd is outside the loop |
| `Space::choose` | `trn_space_keys`, `trn_space_least` | Every bin's loudness in one loop. Then a count by quarter octaves finds a loudness that enough bins reach, and only those are put in order |
| `Link::feel` | `trn_feel` | The loops before the numbers are put in order. `four.hpp` is no longer used by the app; its test still holds it to Enaga's functions |
| `Tape::hear`, `Machines::audio` | `trn_peak`, `trn_tape`, `trn_limit` | The peak, the limiter and the 24-bit packing |

BENCH on the emulator, before and after, in % of a block:

| Case | Peak | Mean | 99 % under |
|---|---|---|---|
| DEFLT | 28.5 to 13.8 | 12.4 to 7.2 | 25.5 to 11.3 |
| BUSY | 31.2 to 20.9 | 16.8 to 10.0 | 25.7 to 15.1 |
| WIDE | 34.1 to 25.8 | 20.9 to 12.7 | 28.5 to 20.0 |
| MODS | 37.9 to 28.7 | 22.1 to 13.7 | 31.2 to 22.0 |
| MAX | 34.0 to 24.2 | 20.9 to 14.3 | 27.9 to 18.4 |

With the codec's loops moved, the saved set and its six scenes of part 1 are made in 2.6 s. What is left while playing is mostly Enaga's own `complex_fft`, `Space::choose`'s putting in order, `Link::slot`
(branchy: left to GCC) and, while STALL is held, `Player::stall`.

**Two things that were slower, so they aren't in:** putting `choose`'s numbers in with a binary search and `memmove`, and a `memcmp` at the top of `same_sound`. Enaga's `memmove` and `memcmp` go a byte at a time:
MODS' peak went from 29 to 46 % with them.

**3. `same_sound`** was 2 % of the processor, in the main loop and not in the audio, because every track is compared every frame. It now sees first whether anything differs at all, which is a quarter of that
while nothing is being modulated. A flag set when a track changes would do away with the rest.

**How to check a change here.** `tests/same.cpp` before and after: the playing code must give the same "H" lines. `build_app.py --loops` says whether each loop was pipelined and at how many cycles.
Then BENCH, on the emulator and on a unit. Someone without cl6x must still be able to build: GCC takes `*.ti.c` too, slowly, so build and run the tests with `ENAGA_TI_CGT=none` as well.

## Measured, on the emulator only

Before the changes of 26 and 28 December, so the load is lower now: see BENCH's figures under "For TI's compiler". 24 December, SPACE on at its starting settings unless it says otherwise. No overruns anywhere.

| | Audio, average | Worst block | A frame of the screen |
|---|---|---|---|
| A track page | 7.3 % | 18 % | 3.0 ms |
| LINK, after a new deal | 9.1 % | 29 % | 0.2 ms |
| The visualizer | 8.7 % | 27 % | 3.5 ms |
| Full bitrate | 10.7 % | 37 % | 4.1 ms |
| 3 kbps | 8.9 % | 38 % | 3.7 ms |
| SPACE | 9.0 % | 29 % | 4.8 ms |
| SPACE with MIX at 0 | 4.5 % | 29 % | 0.1 ms |

Each row is a different few seconds of one dealt set, and sets differ: another gave 16 % at full bitrate. All eight sounds were ready 1.3 s after starting, the pictures 0.18 s later, and all eight could turn 4.2 s after the
sounds. How long eight sounds take depends mostly on how long they are: 0.5 to 11 s from a deal.

While the sides are being made, the screen still draws 26 frames a second.

Run one emulator at a time: they share a card file.

The emulator tool cuts a folder name to eight letters, so there the app's files are in `/ENAGA/DATA/TRANSMIS`. A unit uses the full name. `saving.py` also passed with the cut taken out of a copy of the tool.

Random mashing runs, over 2,900 actions in all across the day's versions, had no overruns or crashes. Before SPACE, the worst audio block in one was 30 %; with SPACE, a run of 143 actions peaked at 37 %. It had been 51 % until
`Link::feel` got a table of logarithms and `Link::slot` a cap, `kFelt`, on the numbers worked out in one go. `tools/peaks.py` finds such peaks, and `soak.py` prints what led to them.
