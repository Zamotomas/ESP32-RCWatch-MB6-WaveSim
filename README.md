# ESP32 RCWatch MB6 WaveSim WWVB (60 kHz) Time Transmitter

A simple WWVB atomic clock signal emulator built for a dual-core ESP32-S. It syncs time over Wi-Fi via NTP, detects the local time zone and DST rules automatically, and broadcasts a 60 kHz time signal through a small coil so radio-controlled watches (like Casio Wave Ceptor or Multi-Band models) can sync indoors where the official NIST signal cannot reach.

## Hardware Setup

You only need an ESP32 board, a resistor, and a short wire coil:

```text
[ESP32 GPIO 25] ----[ 220R - 330R Resistor ]----((( 20-30 turn wire coil )))---- [ESP32 GND]

```

* Wind about 20 to 30 turns of thin wire around a pencil, plastic tube, or small ferrite rod.
* The series resistor is required to limit current from the GPIO pin.
* Range is a few centimeters. Place the watch directly on or next to the coil during reception.

## Configuration

All user settings are inside `config.h`:

* `WIFI_SSID` and `WIFI_PASSWORD`: Your 2.4 GHz Wi-Fi credentials.
* `TZ_MODE`: Set to `0` for automatic time zone and DST detection via IP, or `1` to force a manual zone.
* `TZ_MANUAL_INPUT`: Fallback or manual time zone using an IANA name (e.g. `America/Santiago`, `America/New_York`) or a raw POSIX TZ string.
* `WWVB_ANTENNA_PIN`: Output GPIO for the 60 kHz carrier (default is `25`).
* `CASIO_OFFSET_COMPENSATION_HOURS`: Optional hour offset if your watch is locked to a specific home city (such as `NYC`) and you want to shift the transmitted time.

## Status LED

The onboard LED shows what the ESP32 is doing without needing a serial monitor:

* Medium blink (250 ms): Connecting to Wi-Fi, resolving time zone, or waiting for NTP sync.
* Short pulse every 2 seconds: Clock is synced and waiting for the next minute (`:00`).
* Fast continuous blink (80 ms): Actively transmitting the 60-second WWVB frame.
* Double blink every 2 seconds: Error state (Wi-Fi disconnected or NTP time unavailable).

## Usage

1. Edit `config.h` with your Wi-Fi details.
2. Flash the sketch to your ESP32 using Arduino IDE or PlatformIO (ESP32 Arduino Core 3.x).
3. Put your watch in manual receive mode (`RC` / `GET`) with a US time zone selected (like `NYC`, `CHI`, `DEN`, or `LAX`) and rest it against the coil.
4. Wait 2 to 4 minutes for the watch to lock onto the signal and update.