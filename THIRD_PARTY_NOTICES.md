# Third-party notices

The firmware of esp-speaker is licensed under the GNU General Public License version 3 (see `LICENSE`). It is built with the following libraries and frameworks, which are not
part of this repository and keep their own licenses. The firmware files that CI builds contain them; this file carries their notices with them.

| Component | License | Copyright / source |
|---|---|---|
| [esp-sendspin-core](https://github.com/tobexyz/esp-sendspin-core) (the Sendspin protocol, FLAC decoder) | GPL-3.0 | same author as this project |
| [TLV320DAC3101](https://github.com/yellobyte/TLV320DAC3101) (the DAC driver) | MIT | Copyright (c) Thomas Jentzsch |
| [Adafruit TLV320 I2S](https://github.com/adafruit/Adafruit_TLV320_I2S) (the base of the DAC driver) | MIT | Copyright (c) 2024 Michael Bell and Pimoroni Ltd, Adafruit |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) (I2C access) | MIT | Copyright (c) 2017 Adafruit Industries |
| [Arduino core for the ESP32](https://github.com/espressif/arduino-esp32) (via the pioarduino platform) | LGPL-2.1 | Espressif Systems and contributors |
| [ESP-IDF](https://github.com/espressif/esp-idf) (the framework below the Arduino core) | Apache-2.0 | Espressif Systems |

The LGPL libraries are used unmodified and the firmware can be rebuilt from this repository with `pio run`, with another version of them if you wish.
The development tools (PlatformIO, the compiler) are not part of the firmware.

## MIT License

MIT License (the text is the same for the libraries marked MIT; the copyright holders are the ones named with each library)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software
without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT
OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## Names

Sendspin is a trademark of the Open Home Foundation. ESP32 and ESP-IDF are trademarks of Espressif Systems; Arduino of its owner; Adafruit of Adafruit Industries; TLV320 of Texas
Instruments; Wi-Fi of the Wi-Fi Alliance. They are named here to say what this project works with, not as a claim to them. This project is independent.
