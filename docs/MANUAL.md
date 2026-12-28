# Transmission

Eight machines through one shared bitrate: an instrument for the SmplTrek, on [Enaga](https://github.com/seawaffle/enaga).
Each track rings, crumbles and is kept as a few codec numbers a frame; all eight then compete for the same small budget.

Runs on the SmplTrek emulator; not yet tried on a unit. How it works inside is in [ENGINE.md](ENGINE.md).

## Playing

Lower pads choose a track, silently. Upper pads open its pages; the same pad again, or SELECT, shows the other four knobs.

| Page | Knobs |
|---|---|
| MACHINE | BODY PITCH FALL BOUNCE / LENGTH SPREAD EDGE BREATH |
| STRIKE | MALLET MATTER RING PLACE / PAIR BEND VARY MOVE |
| PATTERN | STEPS HITS SHIFT CHANCE / DIV NOTES ACCENT REST |
| COPY | FRAME STICK KEEP DAMAGE |
| NEED | NEED HOLD MISS PAN |
| MOD | SHAPE SPEED TO DEPTH, of the first modulator / of the second |
| TRICK | TYPE TIME DEPTH CHANCE |

STRIKE (but MOVE), PATTERN and NEED act at once. MACHINE, COPY and MOVE make the sound again in the background: the old
one plays until the new one is ready. PITCH only does so when it crosses an octave.

| Key | | With F1 |
|---|---|---|
| F2 | LINK: RATE HUNGER KIN | the visualizer |
| F3 | PROJECT: TEMPO SWING TUNE MASTER. OK there: files | save |
| F4 | DEAL: WIDE BUSY NEAR LEAVE, pads lock | record, from eight bars ago. Again: to the end of the bar |
| F5 | play, stop | from the top |
| F6 | SPACE: SIZE RATIO DECAY MIX | PERFORM |
| F7 | MIXER: pads mute | |
| F8 | SCENES: DRIFT STRAY | |
| STEP | recall a scene | store it |
| OK | deal the track. Holding its pad: a sibling | deal all eight, but for locked ones |
| CLR | undo a deal or a recall | roll the knobs on screen |
| VALUE | the track | RATE, from anywhere |
| lower pad | choose. On DEAL: lock | mute |
| upper pad | open | deal that page only |

The machines turn as they sound, once all their sides are drawn: a few seconds after a deal. FREEZE stops them and REWIND runs them back.

SPREAD draws a machine's pitches together or apart; 22 is each body as it comes.

MISS is what a machine does when it's passed over on the link, so it matters more the lower RATE is:

| | |
|---|---|
| SKIP | goes on regardless |
| WAIT | stands still until it gets through |
| RUSH | stands still, then catches up fast |
| BREAK | loses a pitch for the rest of that strike, each time |
| STEAL | comes back with a pitch of the machine that pushed it out |

SPACE is one effect that goes from an echo to a room. RATIO in the middle is an echo; turn it either way and the echo smears, then closes up into a room. SIZE goes from a ringing pipe to a long
echo. DECAY at the top holds for ever. MIX also sets how hard it competes for the link, so turning it up takes data from the machines. The page is a print of what is in its three delays: see below.

**DRIFT** (on SCENES) lets the tracks walk between the scenes by themselves. The sixteen are places on a 4 x 4 map, and one track at a time goes to a neighbour, when its loop comes round.

- In a stored scene it becomes that scene's track. In a blank one, a whole new set is dealt as the first track sets out for it, and those that follow take their own parts of the same set.
- Once a blank scene is empty again its set is gone. The next track to go there finds a new one.
- DRIFT is how often each track moves: from every 8 minutes to every 4 seconds. STRAY is how likely one is to go its own way instead of following the others.
- A track you have worked on stays where it is for three minutes. A muted or locked one doesn't move. F1 + OK, or recalling or storing a scene, brings them all together.
- The form and the tuning are those of the scene most of them are in. Tempo, bitrate and SPACE never change by themselves. While a track is locked, the tuning stays.

On the SPACE page each delay is a sheet of lines, high sounds at the top, newest at the right. The lines bend and thicken with the sound in it. At ECHO the three sheets print as one; off it they slip apart
and tilt. DECAY is how heavy the ink is, MIX how bright. The ink wears where little of SPACE got through the link.

On the COPY page, grey lines are the sound as it was, low at the bottom, and black is what the copy kept. Hatched ink is what the copy put where there was no sound. A new copy prints across the old one.

On the NEED page the black band is how much data the track gets, newest at the right, and the lines closing in from above and below are everybody else. A clean hairline is a track at rest; ragged scraps are one
that asks and gets nothing.

MOD has two modulators a track. DEPTH is how far one moves the setting that TO names, either way; at 0 it is off, and at 100 PITCH goes an octave up and down. SPEED is a turn's length, in time with TEMPO.

TRICK is what a track does with its hits. TYPE:

- **SPILL:** the hit comes apart, and its pitches arrive one after another: up, down or scattered. TIME is how long the run takes. Hits during a run are left out.
- **BLOOM:** its pitches gather one by one until the whole hit lands. TIME is how long that takes, so it lands that much late.
- **HANG:** it sticks on a sliver of itself until the next hit. The sliver is a sixteenth of TIME. It lets go when you stop, mute the track or hold DRAIN.

DEPTH is how many of the pitches take part, or how loud it hangs. CHANCE is how often a hit does it. Dealing gives a trick to one or two tracks, sometimes to none.

| SHAPE | |
|---|---|
| WAVE | up and down, smoothly |
| RAMP | climbs, then drops. With DEPTH below 0 it dives |
| STEPS | jumps to a new place each time. On PITCH it keeps to the set's own notes |
| WALK | wanders from one place to the next |
| STARVE | how little of the link the track is getting, from none to all |

PITCH, MALLET, PLACE, LEVEL, PAN, NEED and HOLD move while a sound rings; the rest are taken up by the next strike. MACHINE's and COPY's settings and MOVE are in the sound itself, so it is made four other ways in the background,
and each strike takes the nearest. That takes some seconds: until then the sound is as its knobs say. Dealing a set gives modulators to two or three of its tracks.

On the page both are one ribbon. The first is how high it is, the second how thick, and each name moves with its own. Grey is still to come, but for STARVE, which can't be foreseen.

RATE wanders by itself once it hasn't been touched for a minute of playing: slowly, between about half and double, from 2 to 20 kbps. Turn it and it stops there. Left above 20 kbps, it stays. A project keeps it where you left it.

On the DEAL page the form's name fills the screen and does what the form does. It is cut into eight bands, track 1 at the top. A band jumps when its track strikes, and is dim when that is muted. While DRIFT is up,
a band shows the form of the scene its track is in, so the page is a mix of words until they are together again.

**Locking.** On the DEAL page a lower pad locks its track, and unlocks it. A white tab with its number says so. F1 + OK then deals the others around it: a locked track keeps its machine, pattern, copy, modulators and trick, goes on
in the form it was locked in, and keeps its strip of that word. DRIFT leaves it where it is, and the set's tuning stays as long as any track is locked. The lock is only against those two: OK still deals the track, and a scene still changes it. A project keeps the locks; NEW SET lets
them go. To choose a track from this page, use LEFT and RIGHT.

On the SCENES page the numbers are on their map, which stretches to where the tracks are. Grey is a stored scene, faint a blank one. Each number is cut into eight strips, track 1 at the top, and those of the tracks
in it are lit. A strip jumps when its track strikes, flickers in the next scene just before the track goes there, and is dimmer when it won't move: muted, locked, or worked on in the last three minutes. With DRIFT off
the scene last recalled or stored is lit whole.

LEVEL is on the MIXER page (F7), where the eight can be compared. A column there is as high as its track's level. Its ink wears away when little of the track gets through the link, and prints afresh each time it strikes; between strikes it shows how the last one came
through. A muted one is hollow. The bright numbers are the four on the knobs, the white one the chosen track.

On the PROJECT page the name is hollow until there is a file, solid while the file is up to date, and worn once something has changed. A light runs across it, a strip a sixteenth, sixteen to the bar. SWING widens every
other strip and narrows the next.

DAMAGE has two sorts. SMEAR, HOLES, SHUFL, REWND, FLIP and SHIFT upset the whole tail. SAG, SHED, SPLIT and BORROW leave the strike alone and grow as the machine falls apart: its pitches sink,
go missing from the bottom, open into pairs, or turn into the other machines' pitches.

The small word on the MACHINE page (DRIPS, SPRAY, CATCHES, GROANS, PURRS) is how that machine is made inside, which you hear as it comes apart. It's dealt, with no knob for it.

F1 + OK deals each set in one of seven forms, named as it's dealt and on the DEAL page: INTERLOCK, DUET, SWARM, PROCESSION, CASCADE, FAULT, ISLANDS. All seven come round
before one repeats. BUSY and LEAVE work inside whichever it is.

A sibling changes one thing about a machine and says which: MATTER, FALL, BODY, COPY or PITCH. NEAR sets how far. Its pattern and melody stay.

PERFORM: the lower pads strike, and leaning on one feeds it data. The upper pads hold these. Hold one and press tracks to aim it at them.

| Pad | Held | Harder | Aimed at tracks |
|---|---|---|---|
| LOSS | the last moment again and again, copied from its own copy | falls apart sooner | only theirs |
| FREEZE | everything stands still | | only they do |
| FLOOD | the link opens wide | wider | they get it in full, and the rest make way |
| STARVE | the link nearly closes | closer | they are turned away, and the rest carry on |
| DRAIN | no new strikes: everything rings out. Let go and it is back on the beat | | only theirs stop |
| REWIND | the sounds run backwards | from further on | only theirs |
| STALL | the last moment of what came out goes round: an eighth note, and half that with each step harder, until it is a pitch | shorter | always takes all |


## Saving

It opens with whatever was there last, scenes and all, though stopped. A copy is kept on the card by itself: when it's switched off, and while it runs, a few seconds after
your hands go still.

- **F1 + F3** saves the set and its sixteen scenes as a project. The first time, it makes up a name.
- **OK on PROJECT** opens the files: SAVE, SAVE AS, LOAD, NEW SET, DELETE, BENCH. VALUE or UP and DOWN move, OK chooses, CLR goes back.
- **BENCH** measures how hard the unit works, for development: you don't need it to play. It plays your set and then five of its own for a minute and a half, and shows each one's
  load in % of what there is (highest, average, what 99 % of it stays under) and any dropouts. The line under each is the average, the tick the highest. It is written to
  `/ENAGA/DATA/TRANSMISSION/BENCH.TXT`. CLR stops it. Your set comes back as it was, stopped.
- **CLR undoes a load or a new set,** once there's nothing newer to undo.
- A `+` after the name, and worn letters on PROJECT, mean it has changed since it was last saved. The volume doesn't count, and loading leaves it alone.

Projects are `/ENAGA/DATA/TRANSMISSION/*.TRN` on the card, a few kilobytes each. Copy them to a computer to back them up.

## Recording

F1 + F4 starts a recording that already holds the last eight bars, from a bar line. F1 + F4 again ends it, at the end of the bar, so a take loops as it is. Stopping ends it too, once it has rung out (fifteen seconds at most); F1 + F4 while it rings ends it at once. F4 is red and the length shows at the top while it runs. It works from any page, and just after stopping too.
With less than eight bars behind it, it holds what there is; with nothing playing, what was played by hand for as long as eight bars would be.

The files are `/RECORD/<project> 01.WAV` and so on (`TAKE 01.WAV` when the set has no name): 24-bit stereo at 48 kHz. MASTER doesn't change how loud they are. Ending one takes a second or two more if it was short,
while the card catches up: wait for SAVED before switching off.

Not yet: MIDI, USB outputs.

## The code

`machine` a part as grains; `codec` the MDCT; `copy` its loudest numbers, damaged; `link` the shared budget, the strike's
`Touch` and the held effects; `params` every setting; `deal` the dice; `player` the sequencer and the background worker; `mesh` each machine's
shape; `picture` its portrait from sixteen sides and its data loss; `draw`
and `app` the panel.

    enaga build .                                                # writes build/APP.ENA
    python3 -B ../enaga/tools/host_test.py . --sanitize          # the tests, on the computer
    SETS=40 build/host-test/deal && python3 tools/variety.py     # how different the dealt sets sound
    python3 -B tools/recording.py [folder]                       # records, and compares the file with what came out. Needs numpy
    python3 -B tools/drive.py                                    # plays the app, takes screenshots, times it
    python3 -B tools/soak.py 60                                  # mashes it at random
    python3 -B tools/listen.py out.mp3                           # seven dealt sets, SPACE, damages, works: to hear
    python3 -B tools/peaks.py                                    # the heaviest audio blocks
    python3 -B tools/film.py out.mp4                             # films it, with sound
