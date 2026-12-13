# Requirements: esp-speaker, a Sendspin speaker on an ESP32

**Status: specification, nothing is built** (owner, 2026-12-13). Written on the branch `feat/sendspin-speaker`.

## Goal

An ESP32 board that plays the audio of a Sendspin server (YAACC, Music Assistant, the reference server) in sync with the other speakers of the group: the **`player@v1` role** of the
Sendspin specification (<https://github.com/Sendspin-Protocol/spec>, section *Player messages*, *Playback synchronization*). The first board is the
**YB-ESP32-S3-DAC** (<https://github.com/yellobyte/YB-ESP32-S3-DAC>); other boards come later and must not need a rewrite.

## Requirements

- R1 The device is found by a server (mDNS `_sendspin._tcp`, port 8928, path `/sendspin`, like the visualizer of the sister project) and is played to like any other
  Sendspin speaker: it lists `player@v1`, offers PCM and nothing else in the first version, reports its volume and mute, takes `volume`, `mute` and `set_output_delay`.
- R2 **Sync accuracy as the specification asks** (section 14): in steady state within ±1 ms (target ±0.5 ms) of what the time filter predicts, no speed deviation above
  ±0.5 % (sliding average over 150 ms), corrections not audible; chunks that arrive too late are dropped; underruns recover.
- R3 **First format: PCM, 16 bit, stereo, 44100 and 48000 Hz.** A server must support exactly these (spec: "Servers MUST support `pcm` at ... 16 bit"), so every server can play to the
  device. FLAC and Opus are later steps (D6).
- R4 The board is behind an interface (`Board`): the I2S pins, the start of the DAC, the volume and mute, the choice of the output. **Only the YB-ESP32-S3-DAC is implemented.**
- R5 The protocol, the crypto and the clock are **not written a second time**: they come from the Sendspin core that the visualizer already has (D1).
- R6 Settings (name, output delay, volume) are kept in flash; a web UI and a captive portal for the Wi-Fi like the visualizer (the same user experience).
- R7 Host tests on a computer for everything that is not hardware (protocol, buffer accounting, the sync controller with simulated clocks and drift), CI builds the firmware; **tests
  first** as in the sister project.
- R8 GPL 3 (like YAACC and the visualizer).

## Out of scope for the first version

- Other boards, other codecs (FLAC, Opus), 24 bit, multichannel groups (`set_multichannel_group`), the roles metadata, artwork, controller, visualizer on the same device.
- Pairing (PSK, code) and encrypted unpaired-vs-paired policy beyond the switch of D5.
- The microSD slot of the board (playing local files), the headphone detection and the buttons (apart from the boot button for the reset, as in the visualizer).
- Battery operation.
