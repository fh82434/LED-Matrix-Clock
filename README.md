# 64x32 RGB LED Matrix WLAN-NTP-Uhr (ESP8266 / Wemos D1 Mini)

*[English version available in README.en.md](README.en.md)*

Eine kompakte, vollautomatische WLAN-Uhr auf Basis eines **Wemos D1 Mini (ESP8266)** und eines **64×32 RGB-LED-Matrix-Panels (HUB75)** mit **D1 Mini Matrix Shield V1.4.0** (Brian Lough).

Die Uhr synchronisiert sich stündlich per **NTP** mit einem Zeitserver, berücksichtigt automatisch die **Sommer- und Winterzeit** und regelt ihre Helligkeit **astronomisch anhand von Sonnenauf- und Sonnenuntergang** (vorkonfiguriert für **Pöcking / Starnberg**). In der tiefsten Nachtstufe wird das Datum automatisch ausgeblendet, um maximale Dunkelheit zu erreichen. Künftige Firmware-Updates lassen sich bequem drahtlos per **OTA (Over-the-Air)** einspielen.

![LED Matrix Clock](LED-Matrix-Clock.jpg)
---

## Inhaltsverzeichnis
1. [Funktionen](#1-funktionen)
2. [Hardware-Komponenten & Konfiguration](#2-hardware-komponenten--konfiguration)
3. [Pin-Belegung & Hardware-Workaround (`RX → D4`)](#3-pin-belegung--hardware-workaround-rx--d4)
4. [Installation & Erste Inbetriebnahme](#4-installation--erste-inbetriebnahme)
5. [Drahtlose Updates (OTA)](#5-drahtlose-updates-ota)
6. [Anpassung & Konfiguration](#6-anpassung--konfiguration)
7. [Lizenz](#7-lizenz)

---

## 1. Funktionen

* **Präzise NTP-Zeit & Datum:** Automatische Synchronisation über `de.pool.ntp.org` und `pool.ntp.org` inklusive POSIX-Zeitzonenregel (`CET-1CEST,M3.5.0,M10.5.0/3`).
* **Mehrfarbiges Layout (64×32 Pixel, exakt bündig):**
  * **Obere Zeile:** Stunden in **Weiß**, blinkender Doppelpunkt im Sekundentakt in **Weiß**, Minuten in **Warmgelb/Orange**.
  * **Untere Zeile:** Deutscher Wochentag (`So`–`Sa`) linksbündig und Datum (`TT.MM.`) rechtsbündig in **Braun**.
* **Astronomischer Helligkeits-Dimmer:**
  * Berechnet anhand von Breiten- und Längengrad sowie aktuellem Datum lokal den **Sonnenaufgang** und **Sonnenuntergang** (ohne externe Wetter-API).
  * Sanftes, stufenloses Überblenden (30 Minuten vor bis 30 Minuten nach Sonnenauf-/untergang) zwischen `BRIGHTNESS_DAY` (`100`) und `BRIGHTNESS_NIGHT` (`1`).
  * **Halbierte Grundhelligkeit (`DISPLAY_DRAW_TIME = 35 µs`):** Ermöglicht besonders feine Abstufungen und eine extrem dunkle Nachtstufe.
  * **Nacht-Modus ohne Datum:** Bei Erreichen der minimalen Nachthelligkeit (`BRIGHTNESS_NIGHT`) wird die Datumszeile komplett ausgeblendet.
* **Dauerhaft stabiles WLAN & OTA:**
  * Optimierter Display-Interrupt (`250 Hz` / `0.004 s`) und deaktivierter WLAN-Stromsparmodus (`WIFI_NONE_SLEEP`) sorgen für dauerhafte Erreichbarkeit per Ping, stündliche NTP-Nachsynchronisation und zuverlässige **ArduinoOTA**-Updates.

---

## 2. Hardware-Komponenten & Konfiguration

| Komponente | Spezifikation / Modell | Hinweis |
| :--- | :--- | :--- |
| **LED-Matrix-Panel** | 64×32 Pixel RGB, Pitch P4, **1/16 Scan** (`P4-2121-64*32-16S-HL1`) | Treiber-ICs: `DP5020B` / `SM5166PC` |
| **Adapter-Shield** | D1 Mini Matrix Shield **V1.4.0** (Brian Lough) | Direkt auf den `IN`-HUB75-Port des Panels gesteckt |
| **Mikrocontroller** | Wemos D1 Mini (ESP8266) | Board-Auswahl: `LOLIN(WEMOS) D1 R2 & mini` |
| **Netzteil** | 5 V / 5 A Gleichspannung (25 W) | Anschluss über Schraubklemmen (`5V` / `GND`) am Shield |

### Schalter- und Jumper-Einstellungen am Matrix Shield V1.4.0

* **Strom-Jumper (Diode / Bypass):** Auf **Standardposition in Richtung ESP** stecken (**nicht** auf *Diode Bypass*). Dadurch wird der Wemos über die Schutzdiode vom 5V-Netzteil versorgt, ohne den USB-Port beim Programmieren zu gefährden.
* **Roter 3-fach-DIP-Schalter (`1`, `2`, `3`):** Alle drei Schalter auf **OFF** stellen. Ein 64×32-Panel benötigt keine `E`-Adressleitung.

---

## 3. Pin-Belegung & Hardware-Workaround (`RX → D4`)

Standardmäßig steuert das Matrix Shield das `OE`-Signal (*Output Enable*) über Pin `D4` (GPIO 2). Falls `D4` auf dem Wemos D1 Mini beschädigt ist oder das Panel nicht sauber freischaltet (erkennbar an einem dunkel bleibenden Panel oder einer überhellen 16. Zeile), wird `P_OE` per Software auf **`RX` (GPIO 3)** umgelegt und hardwareseitig gebrückt.

| Matrix-Signal | Shield-Pin | Wemos-Pin | ESP8266 GPIO | Funktion |
| :--- | :--- | :--- | :--- | :--- |
| `LAT` | D0 | D0 | GPIO 16 | Latch-Signal |
| `A` | D1 | D1 | GPIO 5 | Zeilenadresse A |
| `B` | D2 | D2 | GPIO 4 | Zeilenadresse B |
| `C` | D8 | D8 | GPIO 15 | Zeilenadresse C |
| `D` | D6 | D6 | GPIO 12 | Zeilenadresse D |
| `CLK` | D5 | D5 | GPIO 14 | Schiebetakt (Hardware-SPI) |
| `R1` | D7 | D7 | GPIO 13 | Farbdaten (Hardware-SPI MOSI) |
| `OE` | D4 | **RX (gebrückt auf D4)** | **GPIO 3** | Output Enable (Helligkeit / PWM) |

> **Hardware-Brücke:** Auf der Oberseite des Wemos D1 Mini wird eine kurze Drahtbrücke zwischen **`RX`** und **`D4`** eingelötet.  
> **Wichtig beim USB-Flashen:** Da `RX` für die serielle Programmierung über USB benötigt wird, muss diese Brücke während eines USB-Uploads kurz getrennt werden. Bei künftigen **OTA-Updates per WLAN** bleibt die Brücke dauerhaft geschlossen.

---

## 4. Installation & Erste Inbetriebnahme

1. **Arduino IDE vorbereiten:**
   * ESP8266-Boardpaket installieren (`http://arduino.esp8266.com/stable/package_esp8266com_index.json`).
   * Bibliothek **PxMatrix** (von *2dom* / Dominic Buchstaller) über den Bibliotheksverwalter oder GitHub installieren (`Ticker.h` ist bereits im ESP8266-Core enthalten).
   * Unter *Werkzeuge → Board* **`LOLIN(WEMOS) D1 R2 & mini`** auswählen.
2. **WLAN-Daten eintragen:**
   * Die Datei `LED-Matrix-Clock.ino` öffnen und in den Zeilen 13–14 `DEIN_WLAN_NAME` sowie `DEIN_WLAN_PASSWORT` anpassen (der ESP8266 unterstützt 2,4-GHz-WLAN).
3. **Erster Upload per USB:**
   * Die Drahtbrücke zwischen `RX` und `D4` kurz abziehen.
   * Den Sketch per USB auf den Wemos D1 Mini hochladen.
   * Nach dem Upload den Wemos vom USB trennen, die Brücke `RX ↔ D4` wieder schließen und das 5V-Netzteil anschließen.

---

## 5. Drahtlose Updates (OTA)

Sobald die Uhr im WLAN eingebunden ist, sind keine USB-Kabel mehr nötig:

1. Arduino IDE öffnen (der PC muss sich im selben WLAN befinden).
2. Unter **Werkzeuge → Port** den Netzwerk-Port **`LED-Matrix-Uhr at <IP-Adresse>`** auswählen.
3. Auf **Hochladen** klicken.
4. Auf der LED-Matrix erscheint automatisch die Meldung **`OTA Update`** inklusive Fortschrittsbalken; anschließend startet die Uhr mit der neuen Firmware neu.

*(Hinweis: Bei allen künftigen Sketch-Änderungen müssen die `ArduinoOTA`-Funktionen erhalten bleiben, damit weiterhin drahtlos geflasht werden kann.)*

---

## 6. Anpassung & Konfiguration

Alle wichtigen Parameter befinden sich übersichtlich am Anfang von `LED-Matrix-Clock.ino`:

* **Standort für Sonnenauf- und -untergang:**
  ```cpp
  const double LATITUDE  = 47.964;   // Breitengrad (hier: Pöcking / Starnberg)
  const double LONGITUDE = 11.300;   // Längengrad (hier: Pöcking / Starnberg)
  ```
* **Helligkeit & Dämmerungsdauer:**
  ```cpp
  const uint8_t BRIGHTNESS_DAY    = 80;  // Helligkeit am Tag (0 - 255)
  const uint8_t BRIGHTNESS_NIGHT  =  3;  // Ultra-dunkle Nachtstufe (0 - 255)
  const uint8_t DISPLAY_DRAW_TIME = 35;  // Einschaltzeit pro Zyklus in µs
  const int     FADE_MINUTES      = 30;  // Dämmerungs-Übergang in Minuten
  ```
* **Farben (RGB565):**
  ```cpp
  uint16_t colorHour   = display.color565(255, 255, 255); // Weiß (Stunden)
  uint16_t colorMin    = display.color565(255, 180, 0);   // Gelb/Orange (Minuten)
  uint16_t colorColon  = display.color565(255, 255, 255); // Weiß (Doppelpunkt)
  uint16_t colorDate   = display.color565(160, 82, 20);   // Braun (Wochentag & Datum)
  ```

---

## 7. Lizenz

Dieses Projekt steht unter der **MIT-Lizenz** – Details siehe Datei [`LICENSE`](LICENSE).
