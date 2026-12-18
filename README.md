# ESP32 PN532 NFC Reader

[![License: MIT](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-ESP32-blue)
![Language](https://img.shields.io/badge/language-C%2B%2B%20(Arduino)-00979D)

A standalone NFC/RFID tag logger. An ESP32 drives a PN532 reader, records the **UID and tag family** of every tag presented to it, and serves the log from its own Wi-Fi access point. No phone, router or internet connection is needed.

## What it does

- Starts a Wi-Fi access point (`RFID_Logger`, `192.168.4.1`) and a web UI.
- Reads ISO14443A tags through a PN532 over I2C and records, per tag: UID, tag family, first seen, last seen, scan count.
- Identifies the tag family from the SAK byte: MIFARE Classic 1K/4K, MIFARE Mini, NTAG / Ultralight, MIFARE Plus / DESFire.
- Web UI: live table, delete one entry, clear all, export CSV.
- Holds up to 100 distinct tags in RAM. Timestamps are time since boot (there is no RTC).

**Scope:** the sketch reads tag identifiers only. It does not read, store or transmit sector data, payment-application data or any other card content.

## Hardware

| Part | Notes |
|---|---|
| ESP32 dev board | Uses the default I2C pins below |
| PN532 NFC module | Set the DIP switches to I2C: `SW1 = ON`, `SW2 = OFF` |
| Optional: TP4056 charger + Li-ion cell | For battery operation, see `docs/esp32_pn532_tp4056_poster.html` |

| PN532 | ESP32 |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| VCC | 3.3 V |
| GND | GND |

## Quick start

1. Install the Arduino ESP32 board package and the **Adafruit PN532** library (Library Manager).
2. Open `examples/RFID_Logger.ino`.
3. Change `AP_PASSWORD` (the default is a public placeholder).
4. Select your ESP32 board, compile and upload.
5. Join the `RFID_Logger` network and open `http://192.168.4.1`.

## Repository layout

```
examples/RFID_Logger.ino   the logger sketch (ESP32 + Adafruit_PN532, I2C)
docs/                      hardware reference poster (wiring, power)
libraries/                 bundled third-party PN532 / NDEF libraries and their examples
```

The `libraries/` folder is a snapshot of third-party code, kept for reference and for experimenting with the other PN532 transports (HSU, SPI, I2C, software serial) and NDEF read/write. The logger sketch itself uses Adafruit_PN532, not these copies. Each library keeps its own license file:

- `libraries/PN532*`: PN532 library by Adafruit Industries and Seeed Technology, BSD license (see `libraries/PN532/license.txt`)
- `libraries/NDEF`: NDEF library by Don Coleman, BSD license (see `libraries/NDEF/LICENSE.txt`)

## Responsible use

Use this only with tags you own or have permission to read. Tag UIDs can identify a person's badge or card, so treat a log as personal data: keep it local, and clear it when you are done.

## License

MIT for the original code in this repository (see [LICENSE](LICENSE)). Bundled libraries are under their own licenses, listed above.
