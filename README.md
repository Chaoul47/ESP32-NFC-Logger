# ESP32 PN532 Educational Repository

This repository is organized for learning and experimentation with PN532 NFC/RFID hardware and Arduino development.

## About

This project is designed for educational use, demonstrating how to work with PN532 NFC/RFID modules on Arduino-compatible hardware. It includes multiple transport implementations, sample sketches, and reference documentation to help learners understand how NFC communication works across UART, I2C, SPI, and software-serial interfaces.

## Repository Layout

- `libraries/`
  - `PN532/` - core PN532 Arduino library
  - `PN532_HSU/` - high-speed UART (HSU) transport layer
  - `PN532_I2C/` - I2C transport layer
  - `PN532_SPI/` - SPI transport layer
  - `PN532_SWHSU/` - software serial HSU transport layer
  - `NDEF/` - NDEF helper library for NFC data records

- `examples/`
  - `RFID_Logger.ino` - example sketch for reading RFID/NFC tags

- `docs/`
  - `esp32_pn532_tp4056_poster.html` - reference poster file

## Getting Started

1. Copy the `libraries/` folders into your Arduino `libraries/` directory.
2. Open `examples/RFID_Logger.ino` in the Arduino IDE.
3. Install any required board support and select the target board.
4. Compile and upload the sketch to your ESP32 or Arduino.

## Educational Notes

This repository is structured for study and experimentation. Each interface folder shows how the same PN532 library can operate over different physical transports:

- `HSU`: UART-based communication
- `I2C`: standard I2C bus
- `SPI`: SPI bus
- `SWHSU`: software-emulated serial for boards with one hardware serial port

Use the examples in `libraries/PN532/examples/` and `libraries/NDEF/examples/` to explore tag reading, writing, and peer-to-peer behavior.
