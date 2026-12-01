# PARROT

> **Just want to use it? You don't need anything on this page.**
> Go to **[https://type-two.github.io/parrot-fm/](https://type-two.github.io/parrot-fm/)**: play it in your browser, or plug in your FM-1 and press Install (Chrome or Edge).
> We recommend having M-VAVE's firmware 016 on the FM-1 first: that is what this was tested over.
> The same page puts M-VAVE's own firmware back whenever you like. Everything below is for people who want the code.

A lo-fi resampler for the FM-1 that is a parrot. It listens to a computer over USB (the **window**) or to its own
output (the **mirror**), keeps what it heard on one of four **perches**, and repeats it across the keys: in pitch,
pecked apart into **seeds**, upside down, and as wrongly as the **cheek** knob says. The player never sees a sampler
word; [docs/MANUAL.md](docs/MANUAL.md) says what each control really does.

PARROT is a working name. Nothing here has run on a real FM-1.

## Files

| File | What |
|---|---|
| `guest.h`, `guest_dog.c` | Visitors: another animal's voice on the keys of an empty perch. The dog is `lib/dogvoice` behind a table row; a second visitor is one more file and one more row (`guest.h` says how). |
| `parrot.c`, `parrot.h` | The engine, its own `-O2` unit: the phrase memory, teaching, eight voices, the cheek, the built-in squawk, the routine. Everything from `pr_render` down runs in the audio interrupt. |
| `app.c`, `app.h` | The panel, the four bands of the screen (the drawn parrot among them), and what a cracker keeps. |
| `tests/*.txt` | Simulator checks; `tests/wav/` holds the signals they teach it. `screens.txt` makes the guide's 49 pictures in `docs/img`. |
| `docs/MANUAL.md`, `docs/guide.html` | The user guide, and the same as one file with its pictures inside (`uv run tools/guide.py parrot`). |
| `tools/make_wavs.py` | `uv run` it to make `tests/wav` (a tone, a sweep, six pings at known times, a spoken-like phrase from formants). |
| `tools/check_audio.py` | `uv run` it after `./build.sh parrot host`: measures what the checks recorded against what was taught. |

## Build and check

```sh
./build.sh parrot                         # the chip package and the build's own checks
./build.sh parrot host                    # the Mac simulator and tests/*.txt (but screens.txt)
uv run apps/parrot/tools/check_audio.py   # the measurements on what those recorded
tools/emu.sh parrot 12500 '2500:SCL,2800:FX,3100:REC,3500-3900:n7,4300-5600:n2,4800-5600:n9,7800-9000:n7,9500-10600:n0,9500-10600:n2,9500-10600:n5,9500-10600:n7,9500-10600:n11,9500-10600:n14,9500-10600:n19,9500-10600:n23,11000:SAVE' 2700,3700,5000,5400,8300,10000,10300,12000
apps/parrot/build/host/parrot_host apps/parrot/tests/screens.txt apps/parrot/docs/img   # the manual's pictures
```

`build.sh` prints one line per check file; to see which check failed, run the file by hand and `grep FAIL`.
The chip emulator calls the SEL button `SCL`; a key script it cannot read makes `tools/emu.sh` stop with an `mv`
error and leave the previous run's files in `build/emu`.

## What it can hear

The FM-1 has no microphone and no line input. Sound reaches the parrot two ways only:

- **The window**: USB audio from a computer (`APP_USB_ROUTE`: the platform hands the computer's frames to the render
  instead of mixing them in afterwards). The parrot passes them on to the output itself, so the computer is still
  heard. Proven in the Mac simulator only (`usb_play FILE` stands in for the computer); `tools/emu.sh` cannot feed
  USB audio into the chip emulator.
- **The mirror**: the parrot's own output, taken after the cheek and before the cage cover and MASTER.

## Memory: the real numbers

From the build's report (`./build.sh parrot`, 2026-11-30, with the visiting dog aboard):

| | Used | Of |
|---|---|---|
| App image | 121,780 B | the app's slot in the 1 MB flash |
| RAM for variables | 34,052 B | 98,304 B |
| RAM pool | 309,640 B | 344,064 B |

The pool holds the phrase memory, 278,528 B (68 flash sectors of 4,096 B, see below), a 120 x 120 drawing canvas
(28,800 B) and 2,312 B of the platform's. 34,424 B of pool and 64,252 B of RAM are left over. The dog cost 12,356 B of image and 1,472 B of RAM, and none
of the pool.

All four perches share that one block of 278,528 B. A phrase's **age** is the quality it was taught at, and decides
how much of the block a second costs:

| Age | Kept as | A second costs | The whole memory holds |
|---|---|---|---|
| CHICK | 44,100 Hz, 16 bits, mono | 88,200 B | 3.16 s |
| YOUNG | 22,050 Hz, 16 bits | 44,100 B | 6.32 s |
| GROWN | 22,050 Hz, 8 bits | 22,050 B | 12.63 s |
| OLD | 11,025 Hz, 8 bits | 11,025 B | 25.26 s |
| ANCIENT | 5,512 Hz, 8 bits | 5,512 B | 50.53 s |

Below CHICK the sound goes through a fourth-order low-pass at 0.42 of the new rate before frames are dropped. The
8-bit ages are plain linear 8 bits with no dither: silence stays silent, quiet tails turn gritty. Phrases of
different ages sit side by side; forgetting one closes the gap it leaves.

## What survives power-off

Nothing, until the parrot is given a **cracker** (SAVE). A cracker keeps everything:

- the settings and the routine, in the base's store (`plat_store_save`, 788 B, the visitor and its settings among them);
- every perch's phrase, in the flash's data area with `plat_data_erase` / `plat_data_write`. The data area has 69
  free sectors below the store's own objects (0x97000..0xDBFFF): one holds the perch table and checksums, the other
  68 are the phrase memory byte for byte. So it is not one short phrase that fits in flash: the whole memory does,
  which is why the memory is 68 sectors and not the 76 the pool had room for.

A cracker goes down one sector a frame with the sound stopped (an erase stops everything for 8 to 17 ms on the real
chip, by the base's notes). Sectors the flash already holds are skipped, each written sector is read back, and the
head sector is erased first and written last: a cracker cut short by a power cut leaves the perches empty at the
next start, never wrong (checked in `tests/keep.txt`). How long a full cracker takes on a real FM-1 is not measured;
68 erases suggest one to three seconds.

Whatever was taught or changed after the last cracker is gone at power-off. SAVE is lit while that is the case.

## Checks and measurements (2026-11-30)

Simulator, `./build.sh parrot host`: `basic` `teach` `chop` `mirror` `cheek` `keep` `routine` `visit` `visit_demo`
`guide`, 339 checks, all pass. `guide.txt` holds the user guide's claims against the firmware (the words the top
line says, the values the guide names).
`tools/check_audio.py` on their recordings: 95 measurements, all in range (it writes nothing; `build/host/*.wav` are the recordings). The main ones:

| What | Measured |
|---|---|
| A 440 Hz tone taught, said back on the root key (C4) | 440.000 Hz, 44,068 frames for 44,100 taught, level -0.09 dB, correlation 1.000 |
| An octave up / down | 880.000 Hz in 22,034 frames / 220.001 Hz in 88,135 frames |
| A rising sweep, upright / upside down | correlation 0.999 with the sweep / 0.999 with the sweep reversed |
| CHICK (44.1 kHz, 16 bits), a spoken-like phrase against what it heard | what differs is at -78 dB |
| OLD (11 kHz, 8 bits): noise and distortion on the tone | -44 dB (YOUNG: -60 dB) |
| Six pings at 0, 0.25, 0.5, 0.875, 1.25, 1.5 s: seeds by ear | six seeds, each within 3 ms of its ping plus the 2.9 ms kept from before the sound; each white key says its own ping's pitch |
| A mirror generation against what was played to teach it | correlation 0.999 (generation 2: 22 kHz, 8 bits; what differs is at -29 dB), 1.000 (generation 3: 11 kHz, 8 bits, played an octave down, upside down, cheek 20), 1.000 (generation 4, taught under the cage cover) |
| Cheek 0 / 20 / 50 / 80 / 100: likeness to the tone (correlation) | 1.000 / 0.927 / 0.224 / 0.029 / 0.131; noise and distortion -60 / -62 / -47 / -10 / -11 dB; at 100 the peak is 4.8 dB over the tone's (the squawk) |
| A phrase before a cracker and after power off and on | identical, sample for sample |
| The routine at 150: steps 0, 3, 8 and the next lap | 300 ms, 800 ms and 3,200 ms after step 0, within 3 ms |
| The dog's bark on C3 (through the mirror), said back at the root key | dog 131.048 Hz, parrot 131.052 Hz; the same length (ratio 1.000); wave correlation 0.998; the bark's fall on to its note is there in both (first 15 ms 1.24 and 1.21 times the note) |
| ... an octave up | 262.104 Hz, half the length (0.500) |
| The dog's howl from A2 to E3, said back at the root key | starts and arrives where the dog did (ratio 1.000 each); the glide takes 295 ms in both; pitch within 0.15 cent of the dog's at every 5 ms step; correlation 1.000 |
| ... an octave up | pitches 1.998 and 1.993 times the dog's, the glide half as long to within 10 ms, half the length |
| Four barks at 0, 300, 650, 900 ms: seeds by ear | four seeds, each within 10 ms of its bark; each white key says its own bark on its note |
| The dog's phrase said back faithfully / at full cheek | correlation 0.999 / 0.129 |

Chip emulator (`tools/emu.sh`, the command above), on both flash chips (uc25hq80 and p25q80), no fault, the same
audio on both: the dog asked in, a bark and a howl taught through the mirror (2.50 s), said back from the perch
(correlation 0.9998 with the dog over the first second), a cracker eaten with every sector read back. The
audio-interrupt load the firmware shows (`plat_cpu_pct`, EFFORT on the screen): 1 to 2 % at rest, 10 % while the
dog speaks, 3 % with one of the parrot's notes, 11 % with eight. (The dog only renders while it has something to
say. It and the parrot's own voices do not sound together from the keys, since the dog has the keys only on a
perch with no phrase.)

## Not verified

- Nothing has run on a real FM-1, and nobody has listened: every sound check is a measurement of a WAV.
- USB audio from a real computer (clock drift, level, what macOS or Windows make of the device). The simulator
  hands over the file's frames one for one.
- The cracker's real duration, and a power cut during one, on real flash.
- The built-in squawk is a sawtooth through two formants; whether it sounds like a parrot is a matter for ears.
  The same goes for how the dog sounds here: the parrot reaches its breed, growl, whine, howl time and panting, and
  leaves the rest of `lib/dogvoice`'s settings where `apps/dog` starts them. Growl, whine, panting and the three
  other breeds are reachable and drawn but only the hound's bark and howl were measured.
- Key velocity and pressure curves, light levels, knob acceleration on HEAD / TAIL / SWING.

## Build it

```sh
git submodule update --init --recursive
brew install fribidi
base/tools/setup_toolchain.sh --only jieli,ac79-sdk,python     # Docker must be running
./build.sh parrot          # the package for the FM-1: apps/parrot/build/*.fwsc
./build.sh parrot host     # the same firmware as a Mac program, and its checks
```

Install a package with `base/tools/fm1_install.py apps/parrot/build/NAME.fwsc` (needs `mido` and `python-rtmidi`).
The guide with pictures is `apps/parrot/docs/guide.html`.

## Credit and licence

Made by Monster Robot Soft. Apache-2.0 (`LICENSE`): use it, change it, share it, and keep `NOTICE` with it, which
says who made it first. It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and
felucca-bsp by Leo Kuroshita (`base/`, MPL-2.0). This repository is made from FM-3000 (`2eca93f`), where the work is done.
