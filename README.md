# transmission

**Eight impossible machines through one bad connection, for [Enaga](https://github.com/seawaffle/enaga).** Each track
is a machine that rings and falls apart, kept as a few codec numbers a frame. All eight then compete for the same small
bitrate, and what doesn't get through is what you hear. Leave it running like a music box, or open a track and work on
it.

It is an instrument for the Sonicware SmplTrek.

| | | |
|:-:|:-:|:-:|
| <img src="docs/screens/machine.png" width="256" alt="MACHINE: track 1's machine, drawn from what it sounds like"> | <img src="docs/screens/link.png" width="256" alt="LINK: the eight machines and the bitrate they share"> | <img src="docs/screens/need.png" width="256" alt="NEED: how much of the link one track gets, and everybody else closing in"> |
| MACHINE | LINK | NEED |
| <img src="docs/screens/pattern.png" width="256" alt="PATTERN: a track's steps as rings"> | <img src="docs/screens/deal.png" width="256" alt="DEAL: the form's name, cut into eight bands"> | <img src="docs/screens/space.png" width="256" alt="SPACE: a print of what is in its three delays"> |
| PATTERN | DEAL | SPACE |

## What it does

- **Eight machines**, each struck by its own pattern: a body, a pitch, a mallet, a material, a way of falling apart.
- **One shared link.** RATE is the bitrate all eight share. A machine that is passed over skips, waits,
  rushes, breaks or steals a pitch from the one that pushed it out.
- **A lossy copy per track,** with its own frame size and ten kinds of damage.
- **Dice:** deal a track, a sibling of it, one page, or all eight in one of seven forms, with undo. Lock the tracks you
  want to keep and deal the rest around them.
- **A page to perform on:** strike the machines by hand, and hold pads to lose, freeze, flood, starve, drain, rewind or
  stall the link, for everything or for the tracks you aim at.
- **Two modulators per track,** and a trick: a hit that spills, blooms or hangs.
- **A space** that goes from an echo to a room, and competes for the link like everything else.
- **Sixteen scenes**, and **drift:** leave it running, and the tracks walk between your scenes one at a time, dealing
  new sets in the empty ones.
- **A picture on every page,** printed from what is playing: the machines turn as they sound.
- **Projects on the card**, and the mix recorded to a WAV from eight bars ago, bar line to bar line.

## Quick start

1. Install Enaga on the device ([its instructions](https://github.com/seawaffle/enaga#installing)). transmission needs
   Enaga 1.0.0 or later.
2. Download `TRANSMISSION.ENA` from the [latest release](https://github.com/seawaffle/transmission/releases/latest)
   (or [build it](#building)) and copy it to the card as `/ENAGA/APPS/TRANSMISSION/APP.ENA`.
3. Start it and press **F5**. It plays the set it dealt itself.
4. Press **F1 + OK** until you like what you hear. Select a track with the lower row of pads, open its pages with the
   upper row, and turn knobs A-D.
5. **F1 + STEP 1** stores a scene; **STEP 1** brings it back.

**[The manual](docs/MANUAL.md)** covers every page and control.

## Status

Early, and still changing. It is developed and tested on the SmplTrek emulator, and **has not yet run on a real unit**:
[docs/HARDWARE.md](docs/HARDWARE.md) is the plan for the first session on one. MIDI and tracks over USB aren't there
yet. Until 1.0, projects saved by one version may not load in the next.

## Building

With Enaga's source or SDK set up ([getting started](https://github.com/seawaffle/enaga/blob/main/docs/getting-started.md)):

```sh
enaga build .                                     # writes build/APP.ENA
python3 -B ../enaga/tools/host_test.py .          # the tests, on the computer (--sanitize for ASan and UBSan)
```

`loops.ti.c` holds the inner loops and is meant for TI's C6000 compiler (cl6x). Enaga's getting-started guide says how
to set that up. Without it GCC builds them, and sounds take about two and a half times as long to be made.

The tools below also need the SmplTrek emulator, its folder in `ENAGA_EMULATOR`, and expect this folder and `enaga`
side by side (or Enaga's folder in `ENAGA`):

| | |
|---|---|
| `tools/drive.py` | Plays the app, takes a screenshot of every page into `build/screens`, and times it |
| `tools/saving.py` | Saves, switches off and on again: what was there has to come back |
| `tools/recording.py` | Records, and compares the file with what came out. Needs numpy |
| `tools/bench.py` | Runs BENCH in the emulator, and compares it with a unit's `BENCH.TXT` |
| `tools/soak.py 60` | Mashes it at random for a minute |
| `tools/where.py` | Where the processor's time goes, function by function |
| `tools/peaks.py` | The heaviest audio blocks |
| `tools/listen.py out.mp3` | Seven dealt sets, the damages and the tricks, to listen to. Needs ffmpeg |
| `tools/film.py out.mp4` | Films it, with sound. Needs numpy, OpenCV, Pillow and ffmpeg |
| `tools/variety.py` | How different the dealt sets sound. Needs numpy |

To release, push a version tag (`git tag v0.1.0`, then `git push origin v0.1.0`): the
[Release workflow](.github/workflows/release.yml) runs the tests, builds with the Enaga release that `enaga-app.json`
names, and attaches `TRANSMISSION.ENA` to the tag's GitHub release.

[docs/ENGINE.md](docs/ENGINE.md) is how the sound, the dealing and the pictures work, file by file.

## Licence

[MIT](LICENSE).
