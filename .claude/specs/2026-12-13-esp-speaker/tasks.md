# Tasks (all open; the spec is a plan, owner, 2026-12-13)

- [x] 1. Decide D1 (the core library), D5 (unpaired default), O1 (which board variant). **Done 2026-12-13: D1 yes, D5 default on without pairing, N16R8.**
- [ ] 2. Platform check: build an empty firmware for the YB-ESP32-S3-DAC (N16R8) with PlatformIO (D3), run it on the board (serial output over the USB-C), find the DAC on I2C (0x18).
- [~] 3. **`esp-sendspin-core`** (D1) *(repository created and the current state copied 2026-12-13, the work is merged into `main` of the core; both firmwares use it)* : create the repository, extract `lib/sendspin_core` with its history, move the host tests and the Python interoperability tests, CI (computer tests);
      esp-musicvisualizer takes it by tag; its CI green and **the visualizer checked again on the owner's board**. Then: the roles as plug-ins, the visualizer role as a module.
- [x] 4. **Done 2026-12-14 (`esp-sendspin-core`, `role_player.*`, 87 host tests):** The player role in the core (host tests first): the hello and support object, the state, the commands, the audio chunk parsing, the buffer accounting, stream start/clear/end.
- [x] 5. **Done 2026-12-14 (`sync.*`, 98 host tests):** The sync controller (D7), pure, host tests with simulated clocks, drift and steps.
- [~] 6. The board interface and the YB-ESP32-S3-DAC (D4): DAC start, a test tone through I2S on the speaker and the headphone (the first sound), volume and mute.
      *Written 2026-12-14 (`src/board.h`, `board_yb_esp32_s3_dac.cpp`, `audio_out.*`, test tone on the web page); built by CI only (green 2026-12-14, 1.5 MB of 6.5 MB flash); not yet heard on the board.*
- [~] 7. Firmware glue: the Wi-Fi manager with the captive portal, the web server and page (name, output delay, volume, the unpaired switch), NVS, the mDNS announcement, the network task, the
      audio task with the ring buffer in PSRAM and the I2S driver with the `on_sent` timestamps.
      *Done 2026-12-14 (the part that receives music: 2026-12-14 too, CI green, not tried on the board): the Sendspin listener and the mDNS announcement, the player role with the sync controller, the ring in PSRAM (1 MiB), the DMA timing (`on_sent`), the switch of the rate (44.1/48 kHz). The Wi-Fi manager with the captive portal (open network `Speaker-XXXX`), the web server and page (same layout and CSS as esp-musicvisualizer: Status, Audio, Wi-Fi, System), NVS, settings, OTA. Open: the first run against YAACC (task 8).*
- [ ] 8. Interoperability: the real YAACC server against the host build; then the real board with YAACC (play, pause, seek, volume, mute, a second speaker in the group).
- [ ] 9. The hardware checklist (see design, Testing): 1 hour of playback, sync against another speaker (O5), Wi-Fi interruption, format change.
- [~] 10. Next steps: pairing (D5: **Pairing PSK done 2026-12-19** on branch feat/pairing, code pairing open), ~~FLAC (D6)~~ *(done 2026-12-14, D14, not yet heard on the board)*, more than one server (O6), other boards.

## Moving the shared device code to esp-device-kit (2026-12-18, branch `feat/use-device-kit`)

Step 1 and 2 of `esp-device-kit/.claude/specs/2026-12-18-device-kit/design.md`: the test tone, the volume curve, the event log, the board (`board.h`, `board_yb_esp32_s3_dac`), the audio output (`audio_out`) and the sink
(`speaker_sink`) moved to the kit. What changed here: `state` gives the audio output its controls (`audio_out::setControls`) whenever the settings change, `sendspin_server` gives the sink an observer (`SettingsObserver`) that stores the volume,
mute and output delay of the server's commands in the settings, `state::Guard` is the kit's `kit::Guard`. `lib_deps` pins the kit by commit. Not changed: pages, API, settings in flash, the Sendspin glue.
Open until the owner has tried it: [ ] the sound, the sync and the volume commands from the server on the two boards (same as before).

Step 3 (2026-12-19): the settings store (`store`) and the Wi-Fi manager (`wifi_manager`) moved to the kit too. `main.cpp` gives the kit its `Config` (names: "ESP Speaker", `esp-speaker`, `Speaker-XXXX`, the store namespace `speaker`, which is kept
so that a board that is updated keeps its network, its key and its settings; `resetKeys` = `settings`) and its `Hooks` (device name, "a stream runs", the Sendspin mDNS service, the start of the Sendspin listener). `state.cpp` reads and writes
the settings JSON under the key `settings` through the kit's store. Open until tried on a board: [ ] first start without a network (setup network `Speaker-XXXX` and portal), [ ] joining a network, [ ] an update over the old firmware keeps the network and the name, [ ] roaming between two access points, [ ] factory reset.

Step 4 (2026-12-19): the web server moved to the kit (`web_core`: the page, the captive portal, Wi-Fi scan and save, restart, factory reset, firmware update, the BOOT button). `web_server.cpp` keeps `/api/status`, `/api/settings`, `/api/tone`.
The page is assembled from the kit's parts and `src/speaker_page.h` (title, Status and Audio tabs, Device card, the script of them); it is sent in pieces from flash with its total length (the same answer as before, no copy in RAM).
`test/test_page.cpp` compares it with the old page (`test/fixtures/index_before_device_kit.html`): equal byte for byte up to and after the script; the script has the same lines, the common ones first, one line split in two.
New hooks: `webPassword`, `resetSettings`. Open until tried on a board: [ ] the page loads, all four tabs work (Status updates, settings save, test tone), [ ] a password, [ ] Wi-Fi scan/save, [ ] firmware update from the page, [ ] factory reset from the page and the BOOT button.

## Layers (2026-12-21, branch `feat/layers`)

The speaker takes the structure of `esp-sendspin-device/.claude/specs/2026-12-20-layers/` (task L4): the kit no longer has the pairing, the identity and the sink, so `lib_deps` pins the core, the kit and the device layer. What changed here: `main.cpp` gives the kit the hook `buttonReleased` (BOOT held for 2 s: the pairing window) and calls `sendspin_device::pairing::factoryReset()` from the factory reset; the pairing card and its routes come from the device layer (`PageParts::systemCards`, `extraScript`, `pairing_web::begin` with the callback that ends the connection); the identity is `sendspin_device::loadIdentity` (same key in the store: the identity of an existing speaker stays); the web routes use `sendspin_device::web` for `sp::Json`. Not changed: the settings, the page apart from the card, the Sendspin glue. The page test takes the card away to compare with the old page. Not tried on a board.
- [x] Level (2026-12-21, owner: the speaker on a hi-fi system is not loud): **Extra gain (dB)**, 0 to 9, default 0 (nothing changes unless the owner raises it): the gain of the headphone and line out driver of the DAC (`configureHPL_PGA`), setting `gainDb`, `kit::audio_out::Controls::gainDb`. Tests: the setting; the page test takes the row away to compare with the old page. Not heard on a board; the clipping point of the driver at 3.3 V is not measured, hence the hint in the page at about 6 dB. The kit is pinned by commit (08ad338) until the next tag.
