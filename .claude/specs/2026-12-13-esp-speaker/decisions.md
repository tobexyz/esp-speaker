# Decisions and open points

## Decisions (D1, D2 and D5 confirmed by the owner on 2026-12-13; the others are proposals)

- **D1 (confirmed 2026-12-13) The Sendspin core becomes its own library: `esp-sendspin-core`** (a new repository, a PlatformIO library, taken by the firmware repositories as a git dependency at a tag:
  `lib_deps = https://github.com/tobexyz/esp-sendspin-core.git#v0.1.0`; no submodule, no registry). It is extracted **with its history** from `lib/sendspin_core` of
  esp-musicvisualizer (`git subtree split` / `git filter-repo`), first **unchanged** with its host tests and the Python interoperability tests, so that the visualizer can switch to it
  and the firmware of the visualizer that runs on the owner's board is checked again before anything else changes. Then the session is changed so that the **roles are plug-ins**
  (a role gives its hello entry, its state, handles its messages); the visualizer role moves into the library as a module, the player role is the second module. The leds, the settings
  and the picture stay in the visualizer repository. Alternatives: (a) copy the core into esp-speaker: fastest, the two copies drift apart; (b) the core inside esp-speaker and the
  visualizer takes it from there: wrong dependency direction (the visualizer does not need a speaker repository). The same reasoning as for `yaacc-libs` on the Android side.
- **D2 The first board is the YB-ESP32-S3-DAC only**, behind the `Board` interface; a board is one source file and one PlatformIO environment (owner, 2026-12-13).
- **D3 Platform: PlatformIO with an Arduino 3.x core** (the board is only in Arduino 3.3.6 and newer; the ESP-IDF 5 I2S driver `i2s_std` with its `on_sent` callback is wanted for the
  timing). The official `espressif32` platform of the visualizer is Arduino 2.x; the community platform *pioarduino* is Arduino 3.x. If the board definition is not found, a `boards/`
  directory of this repository gets a copy of the board's JSON. Decide when the first build is tried (task 2).
- **D4 The DAC driver**: start with the yellobyte library for the TLV320DAC3101 (MIT) behind the `Board` interface to get sound early; replace it with a small own register sequence
  behind an `I2cBus` interface (testable on a computer) if the library is in the way (clocks from BCLK without MCLK, the volume curve, the headphone and speaker switching, or the size).
- **D5 (confirmed 2026-12-13) Who may play to the device**: the first version has no pairing; the device has a switch *Allow unpaired servers*, **default on** for the first versions (the device is
  for a home network, like the visualizer; it can be switched off but then nothing can play, because pairing is not there yet). This is the setting of the ESP device only: the default of the
  corresponding setting in YAACC is **not changed** (owner). Pairing (PSK, code) is the next step after sound and sync work (task 10).
- **D6 Codecs**: PCM first. FLAC next (a public-domain decoder such as `dr_flac`, or `foxen-flac`; the ESP32-S3 has the CPU; the decoded blocks go through the same sync controller), then
  Opus (a library for the ESP32; the patent note of the specification applies). 24 bit PCM after that.
- **D7 The sync controller is pure C++**, independent of the I2S driver, fed with (local time of a block's first sample, samples) and the time filter; the glue only provides the
  `on_sent` timestamps. This is what makes the accuracy testable on a computer.
- **D8 The output delay** (`output_delay_ms`) is the owner's setting (the speaker's own delay, wireless speakers on the line output and so on) and is also changed by the server's
  `set_output_delay`; the delay of the DMA and of the DAC is not part of it, the device knows it itself and reports it as `required_lead_time_ms`.

- **D9 (2026-12-14) What was built in the core** (`esp-sendspin-core`, branch `feat/roles-and-player`): the roles are plug-ins of the session (`Role`, `RoleContext`; the visualizer is `VisualizerRole`); the player is
  `PlayerRole` with a `PlayerSink` for the audio side of the device; the sync controller is `SyncController` with a `PcmRing` in memory that the device provides (PSRAM). The device calls
  `render(out, frames, serverTimeOfFirstFrame)` for every block of the DMA: the server time of its first frame is the local time it leaves the DAC, mapped by the time filter, **plus** the
  output delay (the glue computes it; the controller knows no clocks). Corrections: a tolerance of 300 us, then one frame at a time is inserted or dropped as a **slight change of speed over a window of 64
  frames by linear interpolation** (a bare drop or duplicate of a frame clicks: tested with a sine), at most 0.5 % speed, a one-shot resynchronization above 20 ms. In simulation (a simulated DAC asking for
  blocks of 256 frames, clocks that drift by +-30 to 300 ppm) the error stays within 0.5 ms after the first 10 s.
- **D10 `min_buffer_ms` is measured**: the upper tail (99th percentile) of the arrival delay of the last 500 chunks, a look every 50 chunks, three looks in a row for a change (debounced, as the specification
  says); `required_lead_time_ms` is the device's value (O7).

## Open points

- **O1 (answered 2026-12-13) The variant of the board is the N16R8** (16 MB flash, 8 MB octal PSRAM): `board_build.arduino.memory_type = qio_opi`, 16 MB partitions (`default_16MB.csv`),
  flash size 16 MB, USB CDC on boot disabled. The first PlatformIO environment is `yb_esp32s3_dac_n16r8`; an N8R2 environment (quad PSRAM, 8 MB flash, a ring buffer of at most 1 MiB) is
  added only if somebody needs it. With 8 MB of PSRAM the ring buffer can be larger than 1 MiB (for example 4 MiB, about 20 s at 48 kHz); the size is a setting of the board file.
- **O2 The DAC's reset and amplifier-enable pins** are not named in the README text; read the schematic (`doc/` of the board repository) and the pin picture.
- **O3 The DAC's sample rates and the headphone and speaker routing registers**: the TLV320DAC3101 data sheet is in the board repository's `doc/`; check that 44100 and 48000 Hz with a
  clock only from BCLK (no MCLK) are possible (the PLL).
- **O4 The glue shared by both firmware repositories** (the Wi-Fi manager with its captive portal, the web server, the NVS store): copied at first; a second library if it stays equal.
- **O5 How to measure the sync on real hardware** within 1 ms: a click track on two speakers and a recording with a phone is about 1 ms limited by the microphone and the
  recording; a logic analyser on the I2S lines of two devices would be exact (the I2S frame clock of two ESP32 compared). Decide when the hardware test is reached.
- **O6 Multiple servers at the same time** (the specification's rules for several servers, activities and `another_server`): the visualizer takes one server at a time; the speaker needs
  the same first version (the second connection is turned away) and later the arbitration that YAACC's player has (`PlayerArbiter`).
- **O8 The time filter** of the core estimates only the offset of the server's clock (the best round trip of every burst, smoothed), no drift. The simulation of the sync controller assumes a perfect clock
  estimate; on real hardware the offset noise (the round trip asymmetry of Wi-Fi) limits the sync more than the controller does. The specification's time filter is a Kalman filter with a drift term; if the
  hardware test shows an error above 1 ms, the filter is the next thing to improve (in the core, with host tests).
- **O7 Latency of the first start**: `required_lead_time_ms` has to be measured on the board (the DMA depth and the DAC); start with a measured guess and tell the real number in `client/state`.

## D11 (2026-12-14): the header names of the core must not clash with the Arduino core

The first firmware build failed because `esp-sendspin-core/src/base64.h` hid the `base64.h` of the Arduino core (the WebServer library includes it). The header is now `sp_base64.h`. All header files of a library share one include path in the firmware build, so a generic name (`hash.h`, `json.h`, `clock.h`, ...) can clash the same way with a future core version; if one does, rename it with the `sp_` prefix, or move the headers into a folder `sendspin/`.

## D12 (2026-12-14): the DAC reset pin is GPIO21 (answers open point O2)

First test on the board: "Failed to initialize I2C interface!" - the DAC did not answer on I2C. The variant `yb_esp32s3_dac` of the Arduino core defines `TLV_RESET = 21` (solder bridge, closed by default) and `TLV_INT = 48` (bridge open by default); the example of the DAC library pulses the reset pin before the start. The board file now does the same (low 10 ms, high 20 ms), then probes the address 0x18 and says what it found.

## D13 (2026-12-14): how the output time of a block is known

The audio task writes blocks of 240 frames, the size of one DMA buffer (6 buffers, 30 ms). The `on_sent` event of the DMA counts the buffers that were sent and says when the last one was. The first block
that is written waits for the first buffer that was sent, and every further one for the next: a block that was just written leaves after the 5 buffers queued before it. So its first frame is frame
`(sent + 5) * 240` of the stream of the DMA (the zeros before our first block included), with `sent` read when the write returned. A task that comes late reads a larger count, never a smaller one, so the
smallest estimate of the last 24 blocks is the true position (an underrun moves it up, and it is found again after 24 blocks). The time of frame 0 is the event time minus the frames sent, smoothed (1/16).
The time of a block is that plus its position. The event is the end of the DMA transfer into the I2S FIFO, which is a little before the DAC: that constant, the DAC filter delay and the amplifier are what
`output_delay_ms` is for, and the real error has to be measured (O5).

The network task publishes the offset of the server's clock; the audio task adds it and the output delay and gives the server time to the sync controller. Volume, mute and the delay are settings (NVS): a
command of the server changes the settings, a change on the web page is told to the server with `client/state`. `WiFi.setSleep(false)`: the modem sleep delays packets by up to 100 ms.
Open: every volume command writes NVS (a server that ramps the volume writes a lot): persist after a pause.

## D14 (2026-12-14): FLAC

After the move to a better access point the stream was stable, but the weak link was the cause of the cut connections (the server aborts a write that is stuck for a second), so less data helps. FLAC is decoded in the
role of the core (`flac.*`, branch `feat/flac`, RFC 9639: constant, verbatim, fixed and LPC subframes, both Rice methods, wasted bits, all channel assignments, both CRCs; 16 bit, one or two channels, blocks up to
8192) into PCM for the sink, so that the sink, the ring and the sync controller stay as they were. Tested against streams of ffmpeg (11 variants, compared by CRC with what ffmpeg decodes) and the real
`FlacEncoder` of YAACC (24 chunks, two rates). The speaker offers FLAC before PCM. A chunk that does not decode is dropped (counted, logged), the connection goes on.
The buffer capacity that is announced stays 1 MiB (the server counts the bytes as they are sent); the ring of decoded audio is 3 MiB (16 s), because FLAC is about half the size and very quiet audio much less.
