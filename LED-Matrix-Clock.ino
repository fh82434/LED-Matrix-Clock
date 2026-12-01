#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <time.h>
#include <math.h>
#include <Ticker.h>
#include <PxMatrix.h>

// ==========================================
// 1. WLAN & OTA-Einstellungen
// ==========================================
const char* ssid        = "DEIN_WLAN_NAME";
const char* password    = "DEIN_WLAN_PASSWORT";
const char* otaHostname = "LED-Matrix-Uhr";
const char* otaPassword = "";

// ==========================================
// 2. Standort Pöcking / Starnberg & Helligkeit
// ==========================================
const double LATITUDE  = 47.964;   // Breitengrad Pöcking/Starnberg
const double LONGITUDE = 11.300;   // Längengrad Pöcking/Starnberg

const uint8_t BRIGHTNESS_DAY    = 80;  // Helligkeit am Tag (0 - 255)
const uint8_t BRIGHTNESS_NIGHT  = 3;   // Ultra-dunkle Nachtstufe (0 - 255)
const uint8_t DISPLAY_DRAW_TIME = 35;  // Einschaltzeit pro Zyklus in us
const int     FADE_MINUTES      = 30;  // Übergangszeit vor/nach Sonnenauf-/-untergang

// Zeitzone für Deutschland (inkl. Sommer-/Winterzeit)
const char* tz_info   = "CET-1CEST,M3.5.0,M10.5.0/3";

// ==========================================
// 3. Pin-Belegung (inkl. RX -> D4 Workaround)
// ==========================================
#define P_LAT 16
#define P_A   5
#define P_B   4
#define P_C   15
#define P_OE  3   // RX (GPIO 3) gebrückt auf D4 (wegen defekt, sonst 4 eintragen)
#define P_D   12

Ticker display_ticker;
PxMATRIX display(64, 32, P_LAT, P_OE, P_A, P_B, P_C, P_D);

// Farben definieren
uint16_t colorHour   = display.color565(255, 255, 255); // Weiß für Stunden
uint16_t colorMin    = display.color565(255, 180, 0);   // Warmes Gelb/Orange für Minuten
uint16_t colorColon  = display.color565(255, 255, 255); // Weiß für blinkenden Doppelpunkt
uint16_t colorDate   = display.color565(160, 82, 20);   // Braun für Wochentag & Datum
uint16_t colorStatus = display.color565(0, 255, 0);     // Grün für Statusmeldungen

const char* weekDays[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};

unsigned long lastUpdate  = 0;
uint8_t currentBrightness = 255;

void display_updater() {
  display.display(DISPLAY_DRAW_TIME);
}

void showStatusMessage(const char* line1, const char* line2) {
  display.clearDisplay();
  display.setTextColor(colorStatus);
  display.setTextSize(1);
  display.setCursor(4, 6);
  display.print(line1);
  display.setCursor(4, 18);
  display.print(line2);
  display.showBuffer();
  for (int i = 0; i < 20; i++) {
    display.display(DISPLAY_DRAW_TIME);
    delay(2);
  }
}

void calcSunTimesUTC(int year, int month, int day, int &sunriseUTC, int &sunsetUTC) {
  int n1 = floor(275 * month / 9);
  int n2 = floor((month + 9) / 12);
  int n3 = (1 + floor((year - 4 * floor(year / 4) + 2) / 3));
  int doy = n1 - (n2 * n3) + day - 30;

  double deg2rad = M_PI / 180.0;
  double rad2deg = 180.0 / M_PI;
  double lngHour = LONGITUDE / 15.0;
  double zenith  = 90.8333;

  for (int isSunset = 0; isSunset <= 1; isSunset++) {
    double t = doy + (((isSunset ? 18.0 : 6.0) - lngHour) / 24.0);
    double M = (0.9856 * t) - 3.289;
    double L = M + (1.916 * sin(M * deg2rad)) + (0.020 * sin(2 * M * deg2rad)) + 282.634;
    L = fmod(L + 360.0, 360.0);

    double RA = rad2deg * atan(0.91764 * tan(L * deg2rad));
    RA = fmod(RA + 360.0, 360.0);
    double Lquadrant  = (floor(L / 90.0)) * 90.0;
    double RAquadrant = (floor(RA / 90.0)) * 90.0;
    RA = (RA + (Lquadrant - RAquadrant)) / 15.0;

    double sinDec = 0.39782 * sin(L * deg2rad);
    double cosDec = cos(asin(sinDec));
    double cosH = (cos(zenith * deg2rad) - (sinDec * sin(LATITUDE * deg2rad))) / (cosDec * cos(LATITUDE * deg2rad));

    if (cosH > 1.0) cosH = 1.0;
    if (cosH < -1.0) cosH = -1.0;

    double H = isSunset ? (rad2deg * acos(cosH)) : (360.0 - rad2deg * acos(cosH));
    H = H / 15.0;

    double T = H + RA - (0.06571 * t) - 6.622;
    double UT = fmod(T - lngHour + 48.0, 24.0);
    int minutesUTC = (int)round(UT * 60.0);

    if (isSunset) sunsetUTC = minutesUTC;
    else sunriseUTC = minutesUTC;
  }
}

uint8_t getDynamicBrightness(time_t now) {
  struct tm* utc = gmtime(&now);
  int nowMinutesUTC = utc->tm_hour * 60 + utc->tm_min;

  int sunriseUTC = 0;
  int sunsetUTC  = 0;
  calcSunTimesUTC(utc->tm_year + 1900, utc->tm_mon + 1, utc->tm_mday, sunriseUTC, sunsetUTC);

  int riseStart = sunriseUTC - FADE_MINUTES;
  int riseEnd   = sunriseUTC + FADE_MINUTES;
  int setStart  = sunsetUTC  - FADE_MINUTES;
  int setEnd    = sunsetUTC  + FADE_MINUTES;

  if (nowMinutesUTC < riseStart || nowMinutesUTC > setEnd) {
    return BRIGHTNESS_NIGHT;
  } else if (nowMinutesUTC >= riseEnd && nowMinutesUTC <= setStart) {
    return BRIGHTNESS_DAY;
  } else if (nowMinutesUTC >= riseStart && nowMinutesUTC < riseEnd) {
    return map(nowMinutesUTC, riseStart, riseEnd, BRIGHTNESS_NIGHT, BRIGHTNESS_DAY);
  } else {
    return map(nowMinutesUTC, setStart, setEnd, BRIGHTNESS_DAY, BRIGHTNESS_NIGHT);
  }
}

void setupOTA() {
  ArduinoOTA.setHostname(otaHostname);
  if (strlen(otaPassword) > 0) {
    ArduinoOTA.setPassword(otaPassword);
  }

  ArduinoOTA.onStart([]() {
    display_ticker.detach();
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(colorStatus);
    display.setCursor(6, 12);
    display.print("OTA Update");
    display.showBuffer();
    for (int i = 0; i < 15; i++) {
      display.display(DISPLAY_DRAW_TIME);
      delay(2);
    }
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    int width = (progress * 60) / total;
    display.drawRect(2, 24, 60, 4, colorMin);
    display.fillRect(2, 24, width, 4, colorStatus);
    display.showBuffer();
    display.display(DISPLAY_DRAW_TIME);
  });

  ArduinoOTA.onEnd([]() {
    display.clearDisplay();
    display.setCursor(10, 12);
    display.print("Fertig!");
    display.showBuffer();
    for (int i = 0; i < 15; i++) {
      display.display(DISPLAY_DRAW_TIME);
      delay(2);
    }
  });

  ArduinoOTA.begin();
}

void setup() {
  display.begin(16);
  display.setBrightness(BRIGHTNESS_DAY);
  display.clearDisplay();

  showStatusMessage("Verbinde", "WLAN...");

  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  // 17.5 dBm verhindert Spannungsspitzen auf Wemos-Klonen (stabileres WLAN als 20.5)
  WiFi.setOutputPower(17.5);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    yield();
  }

  setupOTA();
  showStatusMessage("Hole Zeit", "via NTP...");

  configTime(tz_info, "de.pool.ntp.org", "pool.ntp.org");

  time_t now = time(nullptr);
  while (now < 100000) {
    delay(250);
    ArduinoOTA.handle();
    yield();
    now = time(nullptr);
  }

  // 0.004s (250 Hz) gibt dem WLAN-Stack doppelt so viel Luft wie 0.002s,
  // bleibt aber für das Auge absolut flimmerfrei!
  display_ticker.attach(0.004, display_updater);
}

void loop() {
  ArduinoOTA.handle();
  MDNS.update();

  if (millis() - lastUpdate >= 1000) {
    lastUpdate = millis();

    time_t now = time(nullptr);

    uint8_t targetBrightness = getDynamicBrightness(now);
    if (targetBrightness != currentBrightness) {
      currentBrightness = targetBrightness;
      display.setBrightness(currentBrightness);
    }

    struct tm* timeinfo = localtime(&now);

    char hourStr[4];
    char minStr[4];
    char dateStr[10];

    sprintf(hourStr, "%02d", timeinfo->tm_hour);
    sprintf(minStr,  "%02d", timeinfo->tm_min);
    sprintf(dateStr, "%02d.%02d.", timeinfo->tm_mday, timeinfo->tm_mon + 1);

    display.clearDisplay();

    // --- Obere Zeile: Uhrzeit (ab x=2 bis x=62 -> 60px breit) ---
    display.setTextSize(2);

    // Stunden in Weiß
    display.setTextColor(colorHour);
    display.setCursor(2, 3);
    display.print(hourStr);

    // Blinkender Doppelpunkt in Weiß
    display.setTextColor((timeinfo->tm_sec % 2 == 0) ? colorColon : 0);
    display.setCursor(26, 3);
    display.print(":");

    // Minuten in Gelb/Orange
    display.setTextColor(colorMin);
    display.setCursor(38, 3);
    display.print(minStr);

    // --- Untere Zeile: Nur anzeigen, wenn NICHT auf maximaler Nachtdimmung ---
    if (currentBrightness > BRIGHTNESS_NIGHT) {
      display.setTextSize(1);
      display.setTextColor(colorDate);

      // Wochentag ohne Komma linksbündig bei x=2
      display.setCursor(2, 22);
      display.print(weekDays[timeinfo->tm_wday]);

      // Datum "01.12." rechtsbündig ab x=26 (endet bei x=62)
      display.setCursor(26, 22);
      display.print(dateStr);
    }

    display.showBuffer();
  }
}
