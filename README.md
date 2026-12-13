# esp-speaker

A Sendspin **speaker** (the `player` role) on an ESP32: it receives the audio of a Sendspin server (YAACC, Music Assistant and others) over Wi-Fi and plays it in sync
with the other speakers of the group.

> **Status.** Idea and specification only, nothing is built yet. See `.claude/specs/2026-12-13-esp-speaker/`.

The first board is the [YB-ESP32-S3-DAC](https://github.com/yellobyte/YB-ESP32-S3-DAC) (ESP32-S3 with a TLV320DAC3101 stereo DAC, a class-D speaker amplifier and a
headphone output). Other boards are meant to be supported later; the board is behind a small interface.

Sister project: [esp-musicvisualizer](https://github.com/tobexyz/esp-musicvisualizer), the Sendspin visualizer for an LED strip.

## License

GNU General Public License version 3 (see `LICENSE`).
