# The first session on a real unit

Nothing here has been done yet. Enaga's own guide is its [getting started](https://github.com/seawaffle/enaga/blob/main/docs/getting-started.md), and its installing steps are in [its README](https://github.com/seawaffle/enaga#installing).

## Before

- The unit needs **Enaga 1.0.0 or a later 1.x**. Apps built for 1.0 are meant to keep running on every 1.x.
- Back up the SD card. Finish and save anything open on the unit.

## Put it on the card

Either copy it: `TRANSMISSION.ENA` from a release, or `build/APP.ENA` after a build, to `/ENAGA/APPS/TRANSMISSION/APP.ENA` on the card, then put the card back and switch on. **F1 + POWER** opens the
menu; choose Transmission.

Or over USB, from this folder, after `pip install python-rtmidi`. In WSL, use Windows' own Python, since WSL can't see the port:

    enaga install . TRANSMISSION       # writes it to the card and starts it
    enaga send .              # or runs it from memory only

If it won't start, the menu says why, and its STATUS page has crash reasons.

## Measure it over USB

The unit can be driven and read from the computer. All of it is in Enaga's [usb-debug.md](https://github.com/seawaffle/enaga/blob/main/docs/usb-debug.md).

    enaga unit status             # AUDIO_LOAD_AVERAGE and AUDIO_LOAD_PEAK, in thousandths
    enaga unit log                # crashes and messages as they happen
    enaga unit screen shot.png    # what the display shows
    enaga unit press F1 OK        # deal all eight

`unit profile` shows where the time goes, function by function.

## Run BENCH first

F3, OK, down to BENCH, OK. It takes a minute and a half or so and makes sound, CLR stops it, and the set in hand comes back afterwards, stopped. Then copy
`/ENAGA/DATA/TRANSMISSION/BENCH.TXT` off the card and compare it with the emulator's:

    python3 -B tools/bench.py path/to/BENCH.TXT        # about five minutes

That prints how much slower the unit is in each case: the figure to multiply every load in `docs/ENGINE.md` by. MAX is meant to be the worst there is, and was
61 % on the emulator, so it may drop out there if the unit is much slower. What matters is DEFLT, BUSY and a few sets of one's own as MINE. Anything under about 70 % at its peak is comfortable.

## Look, listen and note

Turn the volume down first: levels have never been heard on a unit.

1. **It starts.** Time until all eight sounds are ready, until the pictures are, and until machines turn. The emulator took 1 to 8 s, then 0.3 s, then about 5 s.
2. **Press F5 and listen for clicks or dropouts** at RATE low, middle and full, with LEVELs up. Read the load with `unit status`.
3. **F1 + OK many times while it plays.** The old sounds should keep going until the new ones arrive.
4. **PERFORM (F1 + F6).** Strike softly and hard, lean, hold each effect, hold one and press tracks to aim it. Do the pressure curves feel right?
   They are the `lean` and `pressure` lines in `player.cpp` and `link.cpp`.
5. **SPACE (F6).** Turn RATIO slowly through the middle and MIX up and down, over a busy set and a sparse one. Is it always heard? Does DECAY at HOLD ever get too loud?
6. **Knobs.** Too fast or too slow? See `on_encoder` in `app.cpp`.
7. **Screen.** Is the smallest type readable, and is the ink dark enough on paper pages? Is anything too bright?
8. **Turning.** Smooth, or jerky? Do short strikes turn a machine enough to see? The speed is in `Player::turn`.
9. **Pads.** Can you tell the chosen track, muted tracks and who has the link by their lights?
10. **Saving.** Change something, F1 + F3, then switch off and on: is it all there? Does the screen hitch while it saves? With `AUTOSAVE.TRN` deleted from the card, does each start bring a different set?
11. **RATE down slowly on a dealt set.** Do the machines start to wait, rush and borrow, and does it feel like playing?
12. **Leave it running for an hour with DRIFT (F8) about halfway.** Still playing, no crash, still changing? Do tracks change over cleanly, on their loops?
13. **Recording (F1 + F4).** After a dozen bars, press it, wait ten seconds, press it again. How long until SAVED? Does the screen hitch while it catches up? Is there any click, and does the file in `/RECORD` loop cleanly?
14. **MOD.** Deal the page a few times (F1 + the sixth pad). Is each change plain to hear? How long until the machines and copies start to change?
15. **Leave RATE alone** and play on for five minutes. Does its wandering feel alive, or does it get in the way? Is a minute the right wait?
16. **TRICK.** Deal its page a few times (F1 + the seventh pad). Is each trick plain to hear within the whole set? Is anything left hanging after F5, a mute or DRAIN?
17. **Locking.** On DEAL (F4) lock two tracks and press F1 + OK a few times. Do they carry on without a hitch while the rest changes? Can you read the numbers on their tabs?

## If it is too heavy

In this order, cheapest loss first:

1. Turn SPACE's MIX to 0, which removes about a third of the average load. If that is what it takes, `Space::turn` is the part to make faster.
2. If it is only heavy with RATE near the top: see what is next under "BENCH" in `docs/ENGINE.md`.
3. Lower `look` in `Link::slot`, the numbers each offer may bring.
4. Lower `RATE`'s top end in `rate_of`. It's the least-used part of the knob.
5. Move `Link::feel` and the choosing loop into a `.ti.c` file, which TI's compiler builds several times faster than GCC
   (Enaga's `docs/api.md`, "Writing inner loops for cl6x").
6. Halve `Picture::kViews`: half the background work after each deal, and coarser turning.
7. Drop the screen from 30 to 20 frames a second in `init()`.

Record what you measure in `docs/ENGINE.md` beside the emulator's figures.
