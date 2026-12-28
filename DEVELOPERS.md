# Sympathetic Sitar — developer guide

Building from source, installing local builds, cross-compiling for the MOD
Dwarf, the release / publishing workflow, and a full control + DSP reference.

**Using the plugin needs none of this** — see the [README](README.md#install)
to download a prebuilt bundle and drop it in.

## Build from source

```bash
# Debian / Ubuntu
sudo apt install build-essential pkg-config git
```

Clone with submodules (DPF is vendored as one) and build:

```bash
git clone --recurse-submodules https://github.com/stefdoerr/sitar.git
cd sitar
make            # produces bin/sitar.{lv2,vst3,clap} with your host toolchain
```

## Install a local build

**MOD Desktop:**

```bash
./install.sh                       # installs bin/sitar.lv2 to MOD Desktop's plugin dir
```

`install.sh` defaults to `~/Documents/MOD Desktop/lv2/` — the official
user-plugin path on Linux, which survives MOD Desktop reinstalls. To install
alongside MOD Desktop's bundled plugins instead (e.g. for distribution
testing), override with:

```bash
MOD_DESKTOP_PLUGINS=/path/to/mod-desktop-X.Y.Z/mod-desktop/plugins ./install.sh
```

**Generic LV2 host** (Carla, jalv, Reaper, Ardour, …):

```bash
sudo make install                  # to /usr/lib/lv2/
# or for a user-local install:
make install PREFIX="$HOME/.lv2" LV2_DIR="$HOME/.lv2"
```

The plugin URI is `http://sitar.local/plugins/sitar` — hosts will pick it up
on the next scan.

**Desktop VST3 / CLAP:** `make` already produced `bin/sitar.vst3` and
`bin/sitar.clap` — copy them into the system plugin folders listed under
[Install → Desktop DAWs](README.md#desktop-daws--vst3--clap-linux--windows--macos)
in the README.

## Tests

```bash
make test        # host-less DSP regression tests, compiled + run under AddressSanitizer
```

Each `tests/test_*.cpp` is a plain `main()` compiled directly against the
plugin source and DPF — no host required.

## MOD Dwarf cross-compile (Docker)

The only host requirement is Docker. From a clean machine:

```bash
make dwarf-image          # one-time, ~30-60 min — builds Docker image with the aarch64 cross-toolchain inline
make dwarf                # cross-build + scp to Dwarf at 192.168.51.1
```

`make dwarf` is `make dwarf-build && make dwarf-deploy`. The bundle lands
locally at `bin/dwarf/sitar.lv2` (also pushed to `/root/.lv2/` on the
device). Override defaults on the command line:

```bash
make dwarf DWARF_HOST=sitar.local DWARF_USER=admin DWARF_LV2DIR=/usr/lib/lv2
```

The vendored Docker setup (toolchain targets glibc 2.27 + gcc 9.4.0, the
Dwarf's exact ABI) lives in [`mod-build/`](mod-build/README.md).

## Side-by-side beta builds

For A/B testing, the same source can be built as a second plugin with a
distinct URI / unique-id by setting `BETA=1`:

```bash
make beta                                    # builds bin/sitar-beta.lv2
MOD_DESKTOP_PLUGINS=/path/to/mod-desktop/plugins BETA=1 ./install.sh
```

The beta and stable bundles can co-exist on the same host; the beta
shows up as **"Sitar (Beta)"** under brand **"Stefan"**.

## MOD Cloud Builder

[`mod-build/sitar.mk`](mod-build/sitar.mk) is a mod-plugin-builder recipe that
builds the tagged release from GitHub (`make release` bumps its tag). On each pushed tag,
[`.github/workflows/mod-release.yml`](.github/workflows/mod-release.yml) uses it twice:

- **units:** builds the MOD Duo, Duo X and Dwarf bundles with the prebuilt
  `cbix/mod-plugin-builder:<platform>` images and attaches them to the release.
- **cloud:** [`mod-build/cloud_build.py`](mod-build/cloud_build.py) sends it to the
  [MOD Cloud Builder](https://builder.mod.audio) as a persistent build (what its upload page does)
  and puts the returned install link, which installs the plugin from the browser onto a unit
  connected over USB, in the release notes. The README points at the latest release's link.

Both wait for the release `make release` creates. To redo an existing release, run the workflow by
hand (Actions > mod-release > Run workflow) with its tag; with a commit or branch instead, it only
builds, and the bundles are the run's artifacts.

The Duo and Duo X images (cbix publishes `modduo`, `modduox`, `moddwarf`, not the `-new` toolchains
the Cloud Builder uses) compile with GCC 4.9: no brace-initialising a struct whose members have
defaults (give it a constructor). `make test` checks the plugin compiles as C++11, which catches it.

## Project layout

```
.
├── plugins/Sitar/             — the DPF plugin (C++ DSP + modgui)
│   ├── SitarPlugin.cpp        — main DSP, scale tables, audition
│   ├── CombFilter.hpp         — fractional-delay feedback comb filter
│   │                            with in-loop tanh saturator
│   ├── StringBank.hpp         — the strings four at a time (SIMD), same sums as CombFilter + VowelSweep
│   ├── DistrhoPluginInfo.h    — DPF plugin metadata; conditional
│   │                            stable / beta identity via SITAR_BETA
│   ├── modgui/                — MOD pedalboard GUI (HTML/CSS/JS/sprite)
│   ├── modgui.ttl             — MOD GUI declaration
│   └── Makefile               — DPF build glue (BETA=1 retags here)
├── docs/manual/               — beginner PDF manual (HTML source + generated
│                                PDF; `make manual` re-renders via Chrome)
├── tests/                     — host-less DSP regression tests (`make test`,
│                                runs under AddressSanitizer)
├── dpf/                       — DISTRHO Plugin Framework (git submodule)
├── mod-build/                 — Self-contained Dwarf cross-build setup
│   ├── Dockerfile             — vendored mod-plugin-builder Dockerfile,
│   │                            inline aarch64 toolchain build
│   ├── build-plugin.sh        — runs inside the container; rsyncs source,
│   │                            does the host TTL pass + aarch64 .so build
│   └── README.md              — Dwarf cross-build walkthrough
├── Makefile                   — top-level build + install + Dwarf targets;
│                                BETA=1 builds the side-by-side beta bundle
└── install.sh                 — convenience installer for MOD Desktop
                                 (BETA=1 to install sitar-beta.lv2)
```

## Cutting a release

`make release version=X.Y.Z` creates the GitHub release with the Patchstorage
LV2 bundles and the PDF manual. GitHub Actions then adds the rest to the same
release automatically: the desktop **VST3 / CLAP** for Linux, Windows, and macOS,
and the MOD Duo / Duo X / Dwarf bundles with their install link (see "MOD Cloud
Builder").

## Publishing to Patchstorage

`make patchstorage` cross-builds the plugin for the three targets
patchstorage.com's LV2-plugins platform supports and publishes it, reusing
Patchstorage's own prebuilt toolchain images. See
[`patchstorage-build/README.md`](patchstorage-build/README.md) for details.

| Target | Arch / ABI | glibc |
|---|---|---|
| `linux-amd64` | x86-64, SSE2 | 2.27 |
| `rpi-aarch64` | AArch64 | 2.27 |
| `patchbox-os-arm32` | 32-bit armhf + NEON hard-float | 2.31 |

**Prerequisites:** Docker, `jq`, and Python 3 with `requests`/`click`/`rdflib`.
A dedicated env is cleanest — it survives `make clean` (which wipes `build/`):

```bash
conda create -y -n patchstorage-uploader python=3.12 pip
conda run -n patchstorage-uploader pip install requests click rdflib
```

Then `conda activate patchstorage-uploader` before `make`, or pass
`PYTHON="$(conda run -n patchstorage-uploader which python)"`.

**Targets:**
- `make patchstorage-build` — build all three bundles into `build/patchstorage/`
- `make patchstorage-prepare` — assemble + generate metadata for inspection under `build/ps-upload/dist/`
- `make patchstorage PS_USER=<username>` — build + prepare + publish (prompts for the password; nothing stored)

A modgui **screenshot** must be present in the bundle (Sitar ships one), and the
repo-root `patchstorage.json` supplies `source_code_url` / `donate_url`. The three
bundles are also attached to GitHub releases (via `make release`), with
`linux-amd64` replacing the old `linux-x86_64` asset.

## Controls & DSP reference

Every control in detail, and the DSP behind it. (The [PDF
manual](docs/manual/sitar-manual.pdf) covers the same ground for players; this
is the terse engineering version.)

* **Up to 48 sympathetic strings**, each one a comb-filter resonator with
  fractional-delay tuning, per-string damping, and an in-loop tanh
  saturator so a single string can't dominate when its resonance
  frequency is excited
* **STRINGS** knob (1–48) — picks how many strings ring at once,
  starting from the root upward through the scale
* **Scale + Root selectors** (LV2 enum parameters — also appear in the
  cogwheel settings of any LV2 host)
  * 14 Western scales (major / minor / modes / pentatonics / blues /
    pythagorean / chromatic)
  * 4 Turkish makams (Rast, Uşşak, Hicaz, Saba) with proper neutral
    intervals (11-limit + 13-limit Just intonation)
  * 6 Hindustani ragas (Yaman, Bhairav, Bhairavi, Todi, Marwa, Malkauns)
* **Root** as a pitch class (C / C# / D / … / B) — paired with the OCT
  knob it covers C2 through C8
* **OCT** (2–6) — absolute octave for the root pitch class. Default 3
  puts the root at C3 (≈131 Hz); higher octaves leave only upper
  harmonics of the input to excite the strings, for shimmer-only effects.
* **Custom scales** — beyond the built-ins, define your own microtonal
  tuning (ratios like `3/2` or cents like `347.4`) in the pedal's scale
  editor (the ✎ button). Up to 8 user scales, saved with the pedalboard;
  they appear in the SCALE menu alongside the presets. Per-string
  frequencies are computed internally — there are no per-string knobs or
  ports to manage. See the manual's *Make your own scale*.
* **Decay** with a curve that pushes the audible sustain range into the
  lower half of the knob (knob travel ≈ change in ring time). The ring
  time is the same for every string: each gets its own feedback,
  fb^(261.63 Hz / f), so it loses the same per *second* as a C4 string
  (a comb loses a fixed fraction per trip round its loop, so with one
  shared feedback each octave up rang half as long and the bass drowned
  the high shimmer). Capped at fb = 0.998 to prevent infinite resonance
  build-up. `tests/test_ring_time.cpp` pins C3 vs C5 within ±25%.
* **Detune** — every string sits a fixed ±3 cents off its just-intonation
  pitch (a hash of its slot, so presets are reproducible), below the pitch
  JND, like a human tuner. It keeps Bloom stable: JI strings share exact
  partials (Major at OCT 2: five strings at 981 Hz), which stacks the
  bridge loop gain; a few cents splits them by several resonance widths.
* **Bloom** — shared bridge-bus cross-coupling: every active string is fed
  a small fraction of the others' output through a DC-blocked,
  tanh-saturated bus, mirroring how a real sitar's *tarafs* share one
  physical bridge and excite each other. Adds a subtle ring extension
  and harmonic shimmer. The coupling limit scales with the active string
  count and the *most resonant* string's feedback. Up to v0.3.0 it used one
  shared feedback and exact JI partials, and 216 of 1200 swept
  Scale × OCT × STRINGS × DECAY × BLOOM settings ran away (strings
  sustaining or growing on their own); now none do (`test_ring_time`
  keeps four of those cases as regressions).
* **Jawari** — the sitar's vowel sweep ("ee-eh-ah-oh-oo") on every string
  (`VowelSweep.hpp`). On a sitar the string rolls over the curved jawari
  bridge; as its swing decays the contact point moves and the band of
  overtones it excites sweeps down. Modelled perceptually: per string, a
  peak-following envelope places a resonant band-pass (Q 3) from ~4 kHz at
  the attack down to ~350 Hz as that string's ring fades 30 dB below its own
  peak, added on top like a wah, with a touch of tanh buzz; the knob is the
  depth. It shapes what you hear; Bloom still couples the raw strings.
  Physical bridge models were tried first and measured on a single string:
  a displacement-modulated delay (Välimäki-style) made the string duller, a
  one-sided barrier added a static buzz at one harmonic and ate ~11 dB —
  the real sweep needs distributed contact over the curved bridge, a much
  bigger and costlier model. Cost: per-string filters retune every 16
  samples; 48 strings at JAWARI 1 measured 5.3% vs 3.7% of real time on a
  desktop (13.4% before those optimisations). Around −4 dB under a steady
  drive (the formant parks at 4 kHz), about level-neutral on plucked notes.
  Replaced a wet-sum tanh saturator + 3.5 kHz tilt. A two-formant version
  (F1/F2 following measured i-e-a-o-u vowel formants, Q 3 and Q 6) was
  A/B'd too: the waveforms differed a lot (-6 dB null) but it was not
  audibly different on plucked strings, so the single formant stays.
* **Lead** (`lead_jawari`, default 0) — the same vowel sweep on your *dry*
  sound, following each of your notes; retunes every sample for sharp guitar
  attacks. At 0 the dry path is bit-identical to the input. The strings
  still hear the clean input.
* **Mix** — equal-power dry/wet crossfade (`dry·cos(mix·π/2) +
  wet·sin(mix·π/2)`) so the output stays at roughly constant power
  across the knob.
* **Level** — output trim, ±12 dB, applied post-mix to the L/R bus.
  For the last bit of input↔output matching by ear.
* **Sens** (sensitivity) — input trim into the comb bank, 0..1. Lower
  values cause strings to excite more slowly and quietly at any given
  input level. Sits between the noise gate and the strings.
* **Gate** — input noise gate. Peak-envelope follower with instant
  attack / 80 ms release; mutes only the signal feeding the combs, so
  existing rings keep decaying at the user-set rate. Knob 0..10 maps
  internally to a linear-amplitude threshold (10 ≈ -34 dBFS).
* **Stereo** — 5-mode layout: Mono / Linear Narrow / Linear / Wide
  Narrow / Wide. *Linear* spreads strings monotonically low→left
  high→right; *Wide* alternates edges-to-centre so adjacent scale
  degrees end up on opposite sides; *Narrow* variants halve the pan
  magnitude. Defaults to Wide Narrow.
* **Test Scale** button — plucks each populated string in turn for
  ~2 seconds so you can hear the tuning without needing to play anything.
  Output bypasses dry so only the wet plucks are audible.
* **Strum ↑ / ↓** — two trigger ports (`strum_up`, `strum_down`, LV2
  `pprops:trigger`, so each can sit on its own Dwarf footswitch). Plucks
  every active string once, low→high or high→low, evenly spaced over
  **SWEEP** (20 ms–2 s, default 250 ms). Each pluck is Karplus–Strong:
  one period of fresh white noise per string, through a Jaffe–Smith pluck-position comb
  (β = 0.13, near the bridge — the thin, nasal sitar colour), zero-mean
  (DC would ring the combs' slow 0 Hz mode as a thump) and normalised to
  the same energy on every string. New noise every strum, so no two sound
  alike. One period long, so it never overlaps its own first echo.
  Rejected by ear, with A/B renders: drawn pluck shapes (pulse: thump;
  ± doublet: palm-muted; sawtooth: fake, bass-heavy) and low-passed noise
  (warmer, duller). `tests/test_strum.cpp` checks even energy across
  C2..B6 (within the comb's own 0–3 dB interpolation loss), direction,
  STRENGTH scaling, no DC, fresh noise per strum and the ease-in.
  The strum **eases in**: plucks start at half strength and smoothstep to
  full by 70% of the strings (`kStrumRampStart` / `kStrumRampFrac`, picked
  by ear). Without it an up strum opens on its lowest, longest-ringing
  string at full force out of silence — a kick.
  **STRENGTH** (0..1, default 0.25) scales the pluck. Added after GATE and SENS, so it
  sounds with no input; goes through Bloom, Jawari, Mix and Level like any
  excitation. Re-trigger restarts; ignored during Test Scale.
* **MOD pedalboard GUI** — proper drag-handle, brass-knob film-strip,
  audio jack rendering; renders correctly in MOD Desktop and on Dwarf
  hardware
