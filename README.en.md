# 64x32 RGB LED Matrix Wi-Fi NTP Clock (ESP8266 / Wemos D1 Mini)

*[Deutsche Version in README.md verfügbar](README.md)*

A compact, fully automatic Wi-Fi clock powered by a **Wemos D1 Mini (ESP8266)** and a **64×32 RGB LED Matrix Panel (HUB75)** using Brian Lough's **D1 Mini Matrix Shield V1.4.0**.

The clock synchronizes hourly with an **NTP** time server, handles **Central European Summer/Winter Time (DST)** automatically, and adjusts its brightness **astronomically based on local sunrise and sunset** (preconfigured for **Pöcking / Starnberg, Germany**). At minimum night brightness, the date row turns off completely for a distraction-free night mode. Future firmware updates can be uploaded wirelessly via **OTA (Over-the-Air)**.

![LED Matrix Clock](LED-Matrix-Clock.jpg)
---

## Table of Contents
1. [Features](#1-features)
2. [Hardware Components & Setup](#2-hardware-components--setup)
3. [Pinout & Hardware Workaround (`RX → D4`)](#3-pinout--hardware-workaround-rx--d4)
4. [Installation & Initial Setup](#4-installation--initial-setup)
5. [Over-the-Air (OTA) Updates](#5-over-the-air-ota-updates)
6. [Customization & Configuration](#6-customization--configuration)
7. [License](#7-license)

---

## 1. Features

* **Accurate NTP Time & Date:** Automatic time synchronization via `de.pool.ntp.org` and `pool.ntp.org` using the POSIX timezone string (`CET-1CEST,M3.5.0,M10.5.0/3`).
* **Multi-Color Layout (64×32 pixels, flush-aligned):**
  * **Top Row:** Hours in **White**, blinking colon (1 Hz) in **White**, minutes in **Warm Yellow/Orange**.
  * **Bottom Row:** German weekday abbreviation (`So`–`Sa`) left-aligned and date (`DD.MM.`) right-aligned in **Brown**.
* **Astronomical Brightness Dimmer:**
  * Calculates local **sunrise** and **sunset** offline from latitude, longitude, and date (no external weather API required).
  * Smoothly fades brightness (from 30 minutes before to 30 minutes after sunrise/sunset) between `BRIGHTNESS_DAY` (`100`) and `BRIGHTNESS_NIGHT` (`1`).
  * **Halved Base Duty Cycle (`DISPLAY_DRAW_TIME = 35 µs`):** Provides finer dimming resolution and an ultra-dim night level.
  * **Dark Night Mode:** Automatically hides the bottom weekday/date row once `BRIGHTNESS_NIGHT` is reached.
* **Rock-Solid Wi-Fi & OTA:**
  * Tuned display refresh interrupt (`250 Hz` / `0.004 s`) combined with `WIFI_NONE_SLEEP` keeps the ESP8266 permanently reachable via ping, maintains hourly NTP sync, and ensures reliable **ArduinoOTA** updates.

---

## 2. Hardware Components & Setup

| Component | Specification / Model | Notes |
| :--- | :--- | :--- |
| **LED Matrix Panel** | 64×32 pixel RGB, P4 pitch, **1/16 scan** (`P4-2121-64*32-16S-HL1`) | Driver ICs: `DP5020B` / `SM5166PC` |
| **Adapter Shield** | D1 Mini Matrix Shield **V1.4.0** (Brian Lough) | Plugged directly onto the panel's `IN` HUB75 header |
| **Microcontroller** | Wemos D1 Mini (ESP8266) | Board selection: `LOLIN(WEMOS) D1 R2 & mini` |
| **Power Supply** | 5 V / 5 A DC (25 W) | Connected to the shield's screw terminals (`5V` / `GND`) |

### Jumper & DIP Switch Settings on Matrix Shield V1.4.0

* **Power Jumper (Diode / Bypass):** Set to the **standard position toward the ESP** (**not** *Diode Bypass*). This powers the Wemos from the 5V supply through the protection diode without back-feeding power into your PC's USB port.
* **Red 3-Position DIP Switch (`1`, `2`, `3`):** Set all three switches to **OFF** (64×32 panels do not use the `E` address line).

---

## 3. Pinout & Hardware Workaround (`RX → D4`)

By default, the Matrix Shield routes the `OE` (*Output Enable*) line to pin `D4` (GPIO 2). If `D4` on the Wemos D1 Mini is damaged or fails to drive the panel's `OE` input cleanly (resulting in a blank screen or an overly bright 16th row), `P_OE` is reassigned in software to **`RX` (GPIO 3)** and bridged externally.

| Matrix Signal | Shield Pin | Wemos Pin | ESP8266 GPIO | Function |
| :--- | :--- | :--- | :--- | :--- |
| `LAT` | D0 | D0 | GPIO 16 | Latch signal |
| `A` | D1 | D1 | GPIO 5 | Row address A |
| `B` | D2 | D2 | GPIO 4 | Row address B |
| `C` | D8 | D8 | GPIO 15 | Row address C |
| `D` | D6 | D6 | GPIO 12 | Row address D |
| `CLK` | D5 | D5 | GPIO 14 | Shift clock (Hardware SPI) |
| `R1` | D7 | D7 | GPIO 13 | Color data (Hardware SPI MOSI) |
| `OE` | D4 | **RX (bridged to D4)** | **GPIO 3** | Output Enable (Brightness / PWM) |

> **Hardware Jumper Wire:** Solder a short jumper wire between **`RX`** and **`D4`** on top of the Wemos D1 Mini.  
> **Note for USB Flashing:** Because `RX` is used by the USB-to-serial converter, temporarily disconnect this wire when uploading via USB. For all subsequent **Wi-Fi OTA updates**, leave the wire permanently connected.

---

## 4. Installation & Initial Setup

1. **Prepare the Arduino IDE:**
   * Install the ESP8266 board package (`http://arduino.esp8266.com/stable/package_esp8266com_index.json`).
   * Install the **PxMatrix** library (by *2dom* / Dominic Buchstaller) via the Library Manager or GitHub (`Ticker.h` is built into the ESP8266 core).
   * Select **`LOLIN(WEMOS) D1 R2 & mini`** under *Tools → Board*.
2. **Configure Wi-Fi Credentials:**
   * Open `LED-Matrix-Clock.ino` and replace `DEIN_WLAN_NAME` and `DEIN_WLAN_PASSWORT` on lines 13–14 with your 2.4 GHz Wi-Fi credentials.
3. **Initial USB Upload:**
   * Temporarily disconnect the jumper wire between `RX` and `D4`.
   * Upload the sketch via USB.
   * Unplug USB, reconnect the `RX ↔ D4` jumper wire, and power the clock with the 5V power supply.

---

## 5. Over-the-Air (OTA) Updates

Once connected to Wi-Fi, no USB cable is ever needed again:

1. Open the Arduino IDE (make sure your computer is on the same Wi-Fi network).
2. Select **`LED-Matrix-Uhr at <IP-Address>`** under **Tools → Port** (Network Ports).
3. Click **Upload**.
4. The LED matrix will display **`OTA Update`** along with a progress bar and automatically reboot into the updated firmware.

*(Note: Keep the `ArduinoOTA` routines in any future sketch modifications so wireless updates remain available.)*

---

## 6. Customization & Configuration

All key settings are located at the top of `LED-Matrix-Clock.ino`:

* **Location for Sunrise / Sunset Calculation:**
  ```cpp
  const double LATITUDE  = 47.964;   // Latitude (default: Pöcking / Starnberg, Germany)
  const double LONGITUDE = 11.300;   // Longitude (default: Pöcking / Starnberg, Germany)
  ```
* **Brightness & Twilight Fade Duration:**
  ```cpp
  const uint8_t BRIGHTNESS_DAY    = 100; // Daytime brightness (0 - 255)
  const uint8_t BRIGHTNESS_NIGHT  = 1;   // Ultra-dim night brightness (0 - 255)
  const uint8_t DISPLAY_DRAW_TIME = 35;  // On-time per scan cycle in µs
  const int     FADE_MINUTES      = 30;  // Twilight transition duration in minutes
  ```
* **Colors (RGB565):**
  ```cpp
  uint16_t colorHour   = display.color565(255, 255, 255); // White (Hours)
  uint16_t colorMin    = display.color565(255, 180, 0);   // Yellow/Orange (Minutes)
  uint16_t colorColon  = display.color565(255, 255, 255); // White (Colon)
  uint16_t colorDate   = display.color565(160, 82, 20);   // Brown (Weekday & Date)
  ```

---

## 7. License

This project is licensed under the **MIT License** – see the [`LICENSE`](LICENSE) file for details.
