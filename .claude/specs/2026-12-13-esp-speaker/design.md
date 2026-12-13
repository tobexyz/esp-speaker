# Design: esp-speaker

## The board: YB-ESP32-S3-DAC (facts from its README, read 2026-12-13; the pin tables there are images, so check the board's pin picture)

| | |
|---|---|
| Module | ESP32-S3-WROOM-1, variants **N16R8** (16 MB flash, 8 MB PSRAM, octal) and **N8R2** (8 MB flash, 2 MB PSRAM, quad). **The owner has the N16R8** (O1). |
| DAC | Texas Instruments **TLV320DAC3101**, stereo, with a class-D speaker amplifier (2 x 1.3 W into 8 ohm) and a headphone driver (2 x 65 mW into 16 ohm); a 3.5 mm jack (headphone, headset, or line out of 10 kohm). |
| DAC control | I2C, address **0x18**, **SDA = GPIO8, SCL = GPIO9**. Reset and amplifier enable pins: not named in the README (O2). |
| DAC audio (I2S) | **MCLK = GPIO4** (optional, only with a closed solder bridge), **BCLK = GPIO5, LRCLK/WS = GPIO6, DIN = GPIO7**. GPIO5, 6 and 7 are on solder pads, not on pins; that does not matter for firmware. |
| Other | microSD on GPIO10 to 13 (not used here), status LED on **GPIO47**, buttons: R (reset) and **B = GPIO0** (boot), USB-C through a hub chip (serial, JTAG, upload). |
| Reserved | SPI0 and SPI1 are flash and PSRAM; do not use their pins. The octal PSRAM of the N16R8 takes more pins than the quad one (the range is not in the README: do not use GPIO26 to 37 for anything else, the usual range of these modules). |
| Limits | the speaker drivers are supplied from the 5V pin, 5.5 V at most (never more). |
| Build | the board is in the Arduino core from 3.3.6 and in PlatformIO as `yb_esp32s3_dac` (needs a platform with Arduino 3.x); for 16 MB: `board_build.partitions = default_16MB.csv`, flash size 16 MB; for PSRAM of 8 MB or more: `board_build.arduino.memory_type = qio_opi`; **USB CDC on boot disabled**; manual upload: hold B, press R, release B. |
| Known issue | the left and right channels are swapped with an old version of the ESP32-audioI2S library (not used here; we write I2S ourselves). |

## Architecture

```
 server ──(Wi-Fi, Noise, WebSocket, audio chunks with timestamps)──► network task (core 0)
                                                                        │ parse, buffer accounting, drop late chunks
                                                                        ▼
                                                             PCM ring buffer (PSRAM)
                                                                        │
                                                                        ▼
                                                   audio task (core 1, high priority): the sync controller
                                                     picks samples for the DMA block, inserts or drops a sample when needed
                                                                        │ I2S (IDF i2s_std, DMA, on_sent callback)
                                                                        ▼
                                                    TLV320DAC3101 (clocks from BCLK) ──► speakers / headphone
```

### Layers and where they live

- **`esp-sendspin-core`** (D1, a library): Noise (responder), WebSocket, JSON, hash, ChaCha20-Poly1305, X25519, base64, the clock (time filter), the session (the handshake, hello,
  activation, state, clock bursts, stream start/clear/end) with the **roles as plug-ins**. Plain C++17, no Arduino or ESP-IDF include, tested on a computer. Today these files are in
  `lib/sendspin_core` of esp-musicvisualizer (3132 lines, of which about 1700 are generic: crypto, json, ws, clock; the session mixes in the visualizer in about 17 places).
- **The player role** (a module of the core or of this repo, D1): the `player@v1_support` object and the state, the commands, parsing of the audio chunks (13 byte header: type,
  timestamp, send_ahead), the buffer accounting of the specification (a server may not exceed `buffer_capacity`; the device counts chunk header and payload), `stream/start|clear|end`.
- **The sync controller** (pure, in this repo's core part): see below. Tested with simulated clocks.
- **The firmware glue** (Arduino/IDF, this repo): Wi-Fi and captive portal, web server, NVS settings (like the visualizer; copied first, shared later, O4), the I2S driver, the board.

### The board interface

```
struct BoardPins { int bclk, lrclk, dout, mclk /* -1 none */; };
class Board {
  virtual const char* name();
  virtual BoardPins pins();
  virtual bool begin();                       // power the DAC, clocks, routing; false: no DAC found
  virtual void setVolume(int percent);        // 0..100 mapped by the board to its DAC (dB)
  virtual void setMute(bool);
  virtual void setOutput(Output);             // Speaker, Headphone, Line
  virtual int  outputLatencyMicros();         // DAC filter and driver delay, for the static delay of the report
};
```
`YbEsp32S3Dac` implements it with the TLV320DAC3101 over I2C (0x18; SDA 8, SCL 9). The driver is either the existing Arduino library (`TLV320DAC3101` by yellobyte, MIT) or our own
register sequence behind an `I2cBus` interface (tested against the expected writes on a computer); D4 decides.

### Audio and sync

- **Hello**: `player@v1` only; `player@v1_support`: `supported_formats` = PCM 16 bit stereo 48000, then 44100; `buffer_capacity` = the size of the ring buffer in PSRAM (1 MiB first, about
  5 s at 48 kHz; the owner's N16R8 has 8 MB of PSRAM, so more is possible: the size is a constant of the board file; the N8R2 has only 2 MB, 1 MiB at most). `client/state`: `volume`, `muted`, `output_delay_ms`, `required_lead_time_ms`
  (the DMA depth and the DAC latency, a few tens of ms, measured on the board), `min_buffer_ms` (from the arrival delays of the chunks, the specification's method), `supported_commands` =
  `volume`, `mute`, `set_output_delay`.
- **Time**: the existing time filter (the `client/time` bursts and the estimate of the offset). The server timestamp of a chunk, minus `output_delay_ms`, is translated to the local clock.
- **Playback position**: the I2S runs free from the crystal of the ESP32; the DAC takes its clocks from BCLK, so there is no second clock to drift against. The sync controller knows, for
  every block written to the DMA, the local time at which its first sample leaves the DAC: from the `on_sent` callback of the driver (a timestamp per finished DMA block) plus the DAC latency.
  It compares that with the local time the time filter predicts for the timestamp of the chunk that the block would take its samples from.
- **Start**: the first chunk of a stream (or after a clear): silence is written until the local time of its first sample, then the samples follow (the startup behaviour of section 14.3:
  chunks that are too late are dropped, a chunk partly late is cut at the front).
- **Correction** (section 14.1): the error is checked per block; inside ±1 ms nothing is done; outside, a **sample is inserted or dropped** (a linear interpolation of the neighbours)
  every N frames so that the effective speed stays within 0.5 % and the error is back inside ±1 ms in 10 s at the most; a large error (a seek, an underrun, the first start) is a
  one-shot resynchronization (outside the steady state) by dropping or by silence.
- **Underrun**: silence, the state says so, the stream is picked up again at the next chunk that is on time. `min_buffer_ms` is told again if the arrival delays grow.
- **Volume and mute**: the DAC's digital volume (the TLV320DAC3101 has a range of dB in 0.5 dB steps); the board maps 0..100 to a sensible dB curve. Mute through the DAC's mute bit.
  Kept in NVS and told to the server in `client/state` after each change.
- **Wi-Fi**: station mode, power save off (`WIFI_PS_NONE`) for steady timing; the network task on core 0 with Wi-Fi, the audio task on core 1.

### Server side: what YAACC does with such a device

YAACC (feat/issue356 and later) lists the device as a Sendspin player (mDNS), plays PCM to it in groups with other speakers. The `unpaired` switch of the device decides who may play to it
(D5). Nothing is needed on the YAACC side for the first step.

## Testing

- **Host tests** (CMake, `ctest`, as in esp-musicvisualizer): the player messages and every malformed case; the buffer accounting; the chunk parsing; the time translation; the
  sync controller with a simulated clock, a simulated I2S and an injected drift (+-100 ppm), jitter and a step (seek): error inside ±1 ms in steady state, speed inside ±0.5 %,
  recovery from an underrun; the PCM block making (insert and drop of a sample, volume of the data is not touched); the TLV320DAC3101 register sequence against the expected writes
  (when D4 says own driver).
- **Interoperability**: the real YAACC server against the host build of the device (`esp_sim` like the visualizer: a JUnit test that is not kept in the YAACC repo, as before).
- **Hardware checklist** (task 9): sound on the speaker and the headphone, volume and mute from YAACC, 1 hour of playback without dropout, sync against another speaker (two YAACC speakers
  side by side, a click track recorded with a phone microphone: the offset between the clicks; the aim is within 1 ms, the realistic limit of this measurement is a few ms), Wi-Fi
  interruption and recovery, a stream change (44100 to 48000) without a restart.
