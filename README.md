# JamesOS

<p align="center">
  <img src="assets/jamesos-start.png" alt="JamesOS" width="200">
</p>

JamesOS is independent, open-source firmware for the **M-VAVE FM-1**. It turns the FM-1 into a complete groovebox: polyphonic synths, a drum kit, and a sequencer and song arranger that carry a song from the first loop to the last bar. **JamesOS-K** brings the same sounds and workflow to **SMK-37 family keyboards**, such as the M-VAVE SMK-37 Pro.

A [Gjelly](https://gjelly.com/JamesOS) project by Aaron Grando, a.k.a. James Os.

> **This fork** adds MIDI notes and clock out and a USB AUDIO setting for driving other gear; see [This fork](#this-fork-midi-output-and-usb-audio).
>
> **Install it from your browser:** [homohabilis.github.io/JamesOS](https://homohabilis.github.io/JamesOS/) (Chrome or Edge on a computer, Chrome on Android). Releases: [GitHub releases](https://github.com/HomoHabilis/JamesOS/releases).

**[Install or update](https://gjelly.com/JamesOS/install)** · **[FM-1 manual](https://gjelly.com/JamesOS/manual)** · **[SMK-37 Pro manual](https://gjelly.com/JamesOS/manual-k)** · **[What's new](https://gjelly.com/JamesOS/whats-new)** · **[Command line](https://github.com/aarongrando/jamesos-cli)**

## Current release

**1.0 · Build 3539 · December 1, 2026**

| Product | Device | Firmware identity |
| --- | --- | --- |
| JamesOS | M-VAVE FM-1 | `FM-1_9673539` |
| JamesOS-K | SMK-37 family keyboards | `SMK-37 Pro_9653539` |

Both products share this source tree. Each has its own firmware packages and control layout. The browser [Project Editor](https://gjelly.com/editor) works with the FM-1.

[Release notes](docs/RELEASE-1.0.md) · [Firmware and source downloads](https://github.com/aarongrando/JamesOS/releases/tag/v1.0-build-3539)

## Screens

### JamesOS · FM-1

<table>
  <tr>
    <td align="center"><a href="docs/images/1.0/fm1-chord-step.png"><img src="docs/images/1.0/fm1-chord-step.png" alt="JamesOS · FM-1: a step that holds a chord" width="320"></a><br>A chord on a step</td>
    <td align="center"><a href="docs/images/1.0/fm1-block.png"><img src="docs/images/1.0/fm1-block.png" alt="JamesOS · FM-1: the arranger's BLOCK screen" width="320"></a><br>BLOCK in the arranger</td>
  </tr>
  <tr>
    <td align="center"><a href="docs/images/1.0/fm1-lfo-sync.png"><img src="docs/images/1.0/fm1-lfo-sync.png" alt="JamesOS · FM-1: an LFO synced to one bar" width="320"></a><br>An LFO synced to one bar</td>
    <td align="center"><a href="docs/images/1.0/fm1-punch.png"><img src="docs/images/1.0/fm1-punch.png" alt="JamesOS · FM-1: punch effects in the LOOP 1/4 mode" width="320"></a><br>Punch effects</td>
  </tr>
</table>

### JamesOS-K · SMK-37 family

<table>
  <tr>
    <td align="center"><a href="docs/images/1.0/smk37-home.png"><img src="docs/images/1.0/smk37-home.png" alt="JamesOS-K: sound controls" width="320"></a><br>Sound controls</td>
    <td align="center"><a href="docs/images/1.0/smk37-chord.png"><img src="docs/images/1.0/smk37-chord.png" alt="JamesOS-K: the CHORD screen" width="320"></a><br>Chord mode</td>
  </tr>
  <tr>
    <td align="center"><a href="docs/images/1.0/smk37-step-edit.png"><img src="docs/images/1.0/smk37-step-edit.png" alt="JamesOS-K: editing a held step" width="320"></a><br>Step editing</td>
    <td align="center"><a href="docs/images/1.0/smk37-mixer.png"><img src="docs/images/1.0/smk37-mixer.png" alt="JamesOS-K: the mixer" width="320"></a><br>Mixer</td>
  </tr>
</table>

## Make sounds, patterns and songs

- **Synthesis:** 24 Plaits engines, 128 starting sounds, three synth tracks and a four-lane drum kit made with Plaits percussion. The engines are published on their own as [JamesOS Plaits](https://github.com/aarongrando/jamesos-plaits).
- **Polyphony:** every synth track can be polyphonic, while the sequence plays too, and a step can hold a chord of up to four notes. MPE controllers are supported. On SMK-37 family keyboards, Chord mode turns every key into a full chord.
- **Patterns and songs:** patterns of up to 64 steps with conditions, an arpeggiator, drum retrigger, and a song arranger of up to 64 blocks. Each block can mute tracks, play a fill and carry two song values that your sounds can follow.
- **Sound shaping:** track filters, envelopes, glide and a low-pass gate, two modulation patch slots per track, track LFOs and a global LFO. LFOs can follow the tempo.
- **Effects and mixing:** drive and modulation per track, a shared delay and a shared reverb with sends, master mix controls, and punch effects to play a song live.
- **Projects:** 12 named save slots. On the FM-1 the browser Editor backs up and restores project files.
- **From your computer:** JCP, an open control protocol, and the [jamesos command line](https://github.com/aarongrando/jamesos-cli) read and edit a song while it plays, for you, a script or an AI assistant.
- **Interface:** an HD display with control graphics, filter and envelope curves, and screen-reader support over USB MIDI.

## What's new in 1.0

Polyphony on every synth track, chords on a step, an arranger whose blocks have settings of their own, LFOs that lock to the tempo, a click track with a count-in, and punch effects with modes. On SMK-37 family keyboards, Chord mode and the main sound knobs under your hand on every page. Both products now start from [m-bootloader](https://github.com/jvitkauskas/m-bootloader) 3.0.

See the [release notes](docs/RELEASE-1.0.md) for details.

## Install or update

1. Save your work into a named slot on the instrument.
2. Open the [installer](https://gjelly.com/JamesOS/install) in Chrome or Edge on a desktop computer.
3. Connect your instrument with a USB data cable and follow the installer. It chooses the right package for your instrument.
4. Keep it switched on and connected until the installer reports that it is done.

1.0 installs over JamesOS 1.0b and over M-VAVE's original firmware. A first install also replaces the bootloader with m-bootloader 3.0, and the installer asks you to confirm first; after that it cannot put 1.0b back. Changing firmware can overwrite saved data, and an interrupted update can leave the instrument unresponsive.

## This fork: MIDI output and USB audio

HomoHabilis/JamesOS is JamesOS with SLOOP-style features for driving other gear (a MiniFreak and a P-6 here) from the FM-1. Upstream releases are brought in as they come, so the rest of this page is upstream's.

- **Notes out.** The sequencer's and the arp's notes go out over USB MIDI on each track's channel (`T1 CH`…`T3 CH` on MIDI 1), and the drum lanes' hits on theirs (`D1 CH`…`D4 CH` on MIDI 2). A chord step sends all its notes. The keys go out on the same channels; upstream sends them on a fixed channel per track. `OFF` sends nothing for that track or lane. Notes received over MIDI are not sent back.
- **USB OUT** (the setup page after MIDI 2), knob 1 **USB AUDIO**: `MASTER` or `FULL`. With `MASTER` the MASTER knob sets the speaker, the phones and the audio sent to the computer over USB. With `FULL` the computer gets the mix as with MASTER all the way up, and the knob sets only the speaker and the phones.
- **USB OUT**, knob 2 **CLOCK OUT**: `OFF` or `SEND`. With `SEND` the FM-1 is the clock master: 24 pulses a beat at its tempo, also while stopped, with START as the sequencer starts and STOP as it stops. Upstream's `CLOCK SOURCE` on TEMPO follows an external clock instead; turning one on turns the other off.

GLOBAL with OCT DOWN opens TEMPO; GLOBAL then steps through TEMPO, MIDI 1, MIDI 2 and USB OUT. Both settings are saved with the project in the KIT byte `play_a`, which upstream's FM-1 writes as zero and ignores (the SMK-37 keeps its play settings there). It is the byte earlier fork builds used, so their projects keep the settings, and upstream loads fork projects with CLOCK OUT off and USB AUDIO at MASTER.

These features pass the host tests (`python3 tests/run_midi_seq_out.py`, `python3 tests/run_global_shortcuts.py`). The 1.0-based build has not been tested on hardware yet.

The web installer and the Release workflow below still describe the 1.0b-based fork. JamesOS 1.0 moves to m-bootloader 3.0, so they need rework before a 1.0-based release.

## Web installer

The installer is at **[homohabilis.github.io/JamesOS](https://homohabilis.github.io/JamesOS/)**. `web/` holds its source, a browser installer after SLOOP's (Web MIDI: Chrome or Edge on a computer, Chrome on Android). The Release workflow publishes it with GitHub Pages (Settings → Pages → Source: GitHub Actions), so the page always installs the latest release. The page:

- updates an FM-1 that runs JamesOS (this fork, upstream 1.0a or 1.0b) to this build, after a warning when it runs 1.0a, whose projects 1.0b lists as OLD FORMAT until they are converted with upstream's browser Editor;
- installs the released build 2108 from-V15 package on an FM-1 that runs the official V15, then updates it in a second pass (upstream tested this 2108 to 1.0b upgrade);
- returns an FM-1 to the official V15, which is how an FM-1 on SLOOP or on the official V16 gets here. The page and each release carry M-VAVE's `FM-1_015.fwsc` from [m-vave/fm1_open](https://github.com/m-vave/fm1_open/blob/main/sdk/firmware/FM-1_015.fwsc), unmodified, under Apache-2.0 (licence and notice in `web/licenses/`); m-vave.com now offers only V16. If the page cannot read its copy it falls back to M-VAVE's, then to a file the user selects.

`node web/test_web.mjs` runs its checks against a simulated FM-1 (after `python3 web/base_package.py build/base/jamesos-base-from-v15.fwsc` and `python3 web/base_package.py --v15 build/base/FM-1_015.fwsc` for the package checks). The page has not been used with hardware.

## Releases

Run **Actions → Release → Run workflow** on `main`. Leave the tag empty and the workflow reuses a release tag already on that commit, or names the next build: `v1.0b-midi-2151`, then `2152`, and so on. The build number is also the package identity (`FM-1_9262151`); upstream 1.0b uses `FM-1_967` with its own build numbers, so the two never collide. A tag typed in is released at its own commit when it exists, and created on the run's commit when it does not.

The workflow runs the host tests, builds and validates the firmware with that identity and upstream's FM-1 release flags (below), and only then pushes the tag and publishes the release with the package, upstream's 2108 base, M-VAVE's official V15 with its licence and notice, and their SHA-256 sums. For a run on the default branch it then publishes the installer page from the same files. Pushes to `main` and `claude/**` branches still run the tests and a test build (identity `FM-1_9262149`), but they no longer change the page.

### Existing projects

The update keeps the saved projects where they are, and projects saved with 1.0b load in 1.0. Projects saved with 1.0 cannot be opened by 1.0b. An FM-1 coming from the original V16 firmware starts with twelve empty slots. An FM-1 that still runs 1.0a cannot take 1.0 directly: return it to the original firmware first.

## Accessibility

The [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) reads page names, selected items, control values and messages over USB MIDI. Open it in Chrome or Edge and choose **Connect**.

## Known issues

- The click track setting and the MPE track are not saved. Both are off at power-on.
- The click has no count-in under an external MIDI clock.
- With external clock, JamesOS can join two to three beats late if a master starts clock and playback together.
- Tracks with different step rates can drift at some tempos.
- Drum retrigger repeats can land up to 4.9 ms early.

To [report a problem](https://github.com/aarongrando/JamesOS/issues), include your device, firmware build, the steps that lead to it and what happened.

## Build from source

See [Build instructions](docs/BUILD.md) for the build-3539 commands and the host tests. Both products are built with the open pi32v2 LLVM compiler and the pinned AC79 SDK. The Plaits engines are a git submodule: run `git submodule update --init firmware/plaits` after cloning.

| Directory | Contents |
| --- | --- |
| `firmware/` | Application, loader, hardware support and synthesis libraries; `firmware/plaits` is the [jamesos-plaits](https://github.com/aarongrando/jamesos-plaits) package |
| `assets/` | Inputs for generated firmware data |
| `tools/` | Build, packaging and device utilities |
| `tests/` | Host regression tests and comparison fixtures |
| `web/` | The firmware built for the browser |
| `docs/` | Build instructions, release notes and component notices |

## Licence and credits

JamesOS firmware is **GPL-3.0-only**; see [LICENSE](LICENSE). Third-party components keep their own terms, listed in [Third-party notices](docs/legal/THIRD-PARTY-NOTICES.md).

Built on [Dinghy](https://github.com/zvenson/dinghy) by zvenson and [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita and Hügelton Instruments, with [SLOOP](https://github.com/isod89/sloop-fm1) contributions. The JamesOS Plaits package is GPL-3.0-only as a whole; the Plaits, Braids and stmlib files by Emilie Gillet keep their MIT notices. [m-bootloader](https://github.com/jvitkauskas/m-bootloader) is MIT. JamesOS-K's SMK-37 input and display support derive from M. Geisler's Felucca SMK-37 port. The HD interface uses Chakra Petch under the SIL Open Font License; see the [font notice](docs/legal/HD-FONT-NOTICE.md).

JamesOS and JamesOS-K are independent community projects, unaffiliated with M-VAVE or Mutable Instruments.
