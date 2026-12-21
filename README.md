# esp-speaker

A **speaker for Sendspin** (the `player` role) on an ESP32: it receives the audio of a Sendspin server (YAACC, Music Assistant and others) over Wi-Fi and plays it in sync
with the other speakers of the group.

> **Status.** Works on the YB-ESP32-S3-DAC (N16R8): setup over the captive portal, web UI, test tone, and receiving music (PCM and FLAC, 48 and 44.1 kHz) with the synchronisation;
> tried with tracks from YAACC on two devices. The accuracy of the synchronisation has not been measured yet, and the board is the only one supported. See `.claude/specs/2026-12-13-esp-speaker/`.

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
2. **Wi-Fi** tab: choose your network and save; the device restarts and joins it. It is reachable at `http://esp-speaker.local/` (or the name you gave it).
3. **Audio** tab: choose the output (headphones are the default; loudspeakers or line out), set the volume, press a test tone button. The left button must sound on the left speaker.
4. **System** tab: name, a web password (user `admin`), firmware update (`.bin`). Holding the BOOT button for 10 seconds erases the settings and the network.

The web page has the same layout and style as that of esp-musicvisualizer.

## Playing music

The device announces itself as `_sendspin._tcp` (port 8928, path `/sendspin`) and a Sendspin server (YAACC: *Receivers*, it is found by itself) connects to it. The **Status** tab shows
the connection and the synchronisation (queued audio, the error in milliseconds, corrections, underruns). The device takes FLAC (about half of the data of PCM, better on a weak Wi-Fi link)
and PCM, 16 bit, 44.1 and 48 kHz; the server converts what it plays.

## Pairing

The connection is always encrypted. Without pairing nobody proves who the server is, so by default any server on the network may use the speaker (**Allow any server** in the System tab, on).
To let only your server play, pair it, then switch **Allow any server** off:

1. System tab, **Pairing** card: copy the **token** (`SP:0...`).
2. Enter the token at the server: YAACC (*Settings > Sendspin*, paired devices, add), the web page of esp-multiroom-server, or any Sendspin server that supports the pairing PSK method.
3. The server and the speaker keep a shared secret (a long-term PSK). The **Status** tab then shows *Session: paired*. The speaker keeps up to 8 pairings; **Unpair** on the card removes one.

The token is a secret of this device (anyone who has it can pair a server with it); **New token** makes another one and does not unpair the servers that are paired. A factory reset erases the
pairings and keeps the token.

**Pairing with the code instead of the token.** The Pairing card also shows a **pairing code** (8 digits, made on the first start, kept by a factory reset; **New code** replaces it) and the state of the
**pairing window**. To pair with it, hold the **BOOT button for two seconds** (the window is open for five minutes; holding again closes it), choose the *static pairing code* at the server and type the digits.
The server and the speaker prove to each other that they know the code (CPace, nothing of it is sent), then agree on the long-term PSK. Five wrong codes use the window up; hold BOOT again for a new one.
While a server waits for the window, the Status tab says so. Anyone who sees the code can pair while the window is open, so open it only when you pair. (The dynamic code, where the speaker tells you a new
code each time, is not implemented yet.)

## Tests

The settings are plain C++ and are tested on the computer (the core library comes from a folder `../esp-sendspin-core` or from GitHub; the test tone and the volume curve are tested in esp-device-kit):

```
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

The first board is the [YB-ESP32-S3-DAC](https://github.com/yellobyte/YB-ESP32-S3-DAC) (ESP32-S3 with a TLV320DAC3101 stereo DAC, a class-D speaker amplifier and a
headphone output). Other boards are meant to be supported later; the board is behind a small interface.

The firmware is built from three libraries (the layers are described in [esp-sendspin-device](https://github.com/tobexyz/esp-sendspin-device)): the protocol is [esp-sendspin-core](https://github.com/tobexyz/esp-sendspin-core); the board, the audio output (I2S), the event log, the test tone and the volume curve are in [esp-device-kit](https://github.com/tobexyz/esp-device-kit); what a Sendspin device needs (its identity, the pairing with its card on the System tab, the sink with the ring buffer) is in [esp-sendspin-device](https://github.com/tobexyz/esp-sendspin-device). The kit and the device layer are shared with [esp-multiroom-server](https://github.com/tobexyz/esp-multiroom-server). The settings store, the Wi-Fi manager (setup portal, best access point, roaming) are there too, and the web server with the shared parts of the page (the speaker has its Status and Audio tabs and its Device card).

Sister project: [esp-musicvisualizer](https://github.com/tobexyz/esp-musicvisualizer), a visualizer for Sendspin on an LED strip.

## Level: how loud it can be

The volume (0 to 100 percent) is the analog volume of the DAC; 100 percent is 0 dB, the full output of the DAC. For an amplifier or a hi-fi system that needs more level, the Audio tab has
**Extra gain (dB)**: 0 to 9 dB more on the driver of the 3.5 mm jack (*Headphones* and *Line out*; the loudspeaker amplifier is not affected). The default is 0. A level above about 6 dB can
distort loud music; raise it only as far as you need. The other things that decide the level: the *Output* (headphones or line out), the volume of the server or app that plays and of the
group, and the input level of the amplifier.

## Wi-Fi: several access points

With several access points of the same network name the device joins the strongest one. While it is connected with a weak signal (below -65 dBm) it looks once a minute for another
access point of the network that is at least 8 dB stronger and moves to it; it never moves while music is playing. This made the stream much more stable on a weak link.

## Trademarks

Sendspin is a trademark of the Open Home Foundation. This project is independent: it is not affiliated with, endorsed by or certified by the Open Home Foundation. It implements the open
Sendspin protocol and names it to say what it is compatible with (see the [trademark policy](https://github.com/Sendspin/spec/blob/main/TRADEMARKS.md)); the identifiers of the protocol such as the
mDNS type `_sendspin._tcp` are part of the protocol. The default name of the device is not a Sendspin name on purpose. ESP32 is a trademark of Espressif Systems, Arduino of its owner, Adafruit of Adafruit Industries, TLV320 of Texas Instruments, Wi-Fi of the Wi-Fi Alliance. All other names are the property of their owners.

The libraries that the firmware contains and their licenses are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

GNU General Public License version 3 (see `LICENSE`).
