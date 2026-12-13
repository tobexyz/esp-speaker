# esp-speaker

A Sendspin **speaker** (the `player` role) on an ESP32: it receives the audio of a Sendspin server (YAACC, Music Assistant and others) over Wi-Fi and plays it in sync
with the other speakers of the group.

> **Status.** Work in progress. The device starts, opens a setup network with a captive portal, has a web UI and plays a test tone through the DAC. It does **not** receive music yet
> (the Sendspin connection comes next). Nothing has been tried on a real board yet. See `.claude/specs/2026-12-13-esp-speaker/`.

## Build and flash

PlatformIO with the pioarduino platform (Arduino core 3.x, needed for the ESP-IDF 5 I2S driver). The settings of `platformio.ini` are for the **N16R8** version of the board
(16 MB flash, 8 MB octal PSRAM).

```
pip install platformio
pio run               # build
pio run -t upload     # flash over USB-C (if the board does not enter the boot mode: hold B, press R, release B)
```

## First start

1. The device opens the open Wi-Fi network `Speaker-XXXX`; a phone or computer that joins it opens the setup page by itself (captive portal), otherwise browse to `http://192.168.4.1/`.
2. **Wi-Fi** tab: choose your network and save; the device restarts and joins it. It is reachable at `http://sendspin-speaker.local/` (or the name you gave it).
3. **Audio** tab: choose the output (loudspeakers, headphones or line out), set the volume, press a test tone button. The left button must sound on the left speaker.
4. **System** tab: name, a web password (user `admin`), firmware update (`.bin`). Holding the BOOT button for 10 seconds erases the settings and the network.

The web page has the same layout and style as that of esp-musicvisualizer.

## Tests

The settings, the test tone and the volume curve are plain C++ and are tested on the computer (the core library comes from a folder `../esp-sendspin-core` or from GitHub):

```
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

The first board is the [YB-ESP32-S3-DAC](https://github.com/yellobyte/YB-ESP32-S3-DAC) (ESP32-S3 with a TLV320DAC3101 stereo DAC, a class-D speaker amplifier and a
headphone output). Other boards are meant to be supported later; the board is behind a small interface.

Sister project: [esp-musicvisualizer](https://github.com/tobexyz/esp-musicvisualizer), the Sendspin visualizer for an LED strip.

## License

GNU General Public License version 3 (see `LICENSE`).
