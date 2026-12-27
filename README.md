# SL1D3 · SWTD AUDIO

**One fader that turns your whole setup from one scene into another.** Save two scenes, say BREAK and
DROP: filter, reverb, volume, decay on every synth and drum machine. Then a single fader or pad blends
between them on all devices at the same time. No more turning five knobs on five boxes when the drop comes.
Spoken "slide". Free, offline, no account, no tracking. Windows 10/11, macOS 11 or newer, and Linux.

**Download:** [Releases](https://github.com/swtdr34mz-afk/SL1D3/releases) ·
**Bugs & ideas:** [Discord](https://discord.gg/QEp8KqBcdG) · **Support:** [Ko-fi](https://ko-fi.com/swtdr34mz)

![SL1D3 gliding from BREAK to DROP](docs/glide.png)

## How it works

1. **Capture scene A.** Set your synths to the break sound. Press **CAPTURE BREAK**, turn the knobs that
   should change during the transition (on the synths themselves), press **DONE**. SL1D3 writes down every
   knob you touched and where you left it.
2. **Capture scene B.** Turn the same knobs (and more, if you like) to the drop sound: **CAPTURE DROP**, **DONE**.
3. **Play.** Move the big fader, or hit a pad: every parameter on every device moves from A to B together.

Your synths need to send their knob moves over MIDI (most do: "CC out" or "Param TX" in their MIDI settings),
and their MIDI out has to reach the computer. SL1D3 pairs each input with the output of the same name. If a
device has odd port names: Menu → *Devices* → *Capture knob moves from*. You can also add and edit
parameters by hand.

## On stage

- **Glide pads:** **A** and **B** glide over 1 beat to 16 bars. With incoming MIDI clock the time follows
  the tempo, and a glide can wait for the next beat or bar. Press the pad again to land at once.
- **Throw:** hold it and you are in the other scene, let go and you are back. For fills and one-bar teasers.
- **Your controller:** **MIDI LEARN**, click the fader or a pad, move a fader or hit a pad on your controller.
  A hardware fader picks up softly: after a glide it only takes over once you reach the fader's position
  (a dashed marker shows where your hardware fader is).
- **Phone remote:** **PHONE** at the top shows a QR code. Scan it with your phone (same Wi-Fi): a big crossfader
  with your scene names, the A / B / Glide pads, Throw, the glide time and the transitions. Nothing to install.
  **EDIT** on the phone makes it your own page: hide controls, move and rename them, pick knob or fader and make your own tabs (saved on this computer; **DEFAULT** brings the original back).
- **Keys:** Left / Right = glide to A / B, Space = to the other side, hold Down = throw,
  1–9, Page Up / Page Down = transition.

## Per parameter

- **A and B value**, CC (0–127), 14-bit CC or NRPN.
- **Curve:** Linear, Smooth (slow start and end), Early, Late, or Jump (switches in the middle, for on/off things).
- **Where:** the part of the fader where it moves. A reverb that only opens in the last third, a kick that
  only comes back right at the end.
- The **Now** column shows where every parameter is at this moment.

## Transitions

A setlist of transitions, one per song or per change in a song (Intro → Groove, Break → Drop, Drop → Outro).
Pick them with the list, the keys, two learned pads, or a Program Change on a channel you choose
(Menu → *Program Change picks the transition*). Menu → *Import BR41NROD setlist…* makes one transition
per song of your [BR41NROD](https://github.com/swtdr34mz-afk/BR41NROD) setlist and takes over the MIDI channels of its devices.

## MIDI details

- Only values that change are sent. Each output gets the bandwidth of a 5-pin DIN cable, so twenty
  parameters on one synth never pile up and arrive late: in-between values are skipped, the last one always
  arrives. USB devices can be set to *Fast* (Menu → *Devices*).
- Switching to another transition sends nothing: the synths stay where they are until you move the fader.
- *Send all again* (bottom right) sends every value once more, e.g. after switching a synth on.
- On Windows, older MIDI drivers let only one app use a port at a time. If another app (BR41NROD,
  your DAW) has a synth's port open, SL1D3 shows that device as *busy*.

## Saving

Everything is saved automatically (`SL1D3 Transitions.json`, next to the app settings).
Menu → *Save transitions as…* / *Open transitions…* keeps sets for different gigs.

## Languages

English and Russian (Русский): Menu → *Language / Язык*. On first start SL1D3 follows the language of your computer.

## Building

CMake 3.22+, a C++20 compiler. JUCE 8.0.10 is downloaded by CMake (or put it in `./JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```

The core (curves, capture, glide, pickup, clock, MIDI rate limit) is plain C++ without JUCE and has its own tests.
Releases happen by themselves: when `main` gets a new version number in `CMakeLists.txt`, the Windows,
macOS and Linux downloads are published with the notes from `RELEASE_NOTES.md`, and the news is posted on Discord.

---

SL1D3 is part of [SWTD AUDIO](https://swtdr34mz-afk.github.io/SWTD.audio/), small tools for music makers.
