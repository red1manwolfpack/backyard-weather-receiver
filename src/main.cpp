// Davis Vantage Pro2 weather receiver for a LilyGO T3 LoRa32 (915 MHz)
// Listens to a Davis Vantage Pro2 ISS, measures indoor conditions with an optional BME280,
// uploads to Weather Underground, and serves a dashboard to any tablet at http://weather.local
// Board: LilyGO T3 LoRa32 V1.6.1 (SX1276, 915 MHz).
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <time.h>
#include <U8g2lib.h>
#include <RadioLib.h>
#include <Adafruit_BME280.h>
#include <DNSServer.h>
#if __has_include("secrets.h")
#include "secrets.h"  // optional, private: Wi-Fi and Weather Underground defaults for your own builds
#endif
#include "page.h"  // the dashboard, gzipped: PAGE_GZ, PAGE_GZ_LEN

// ---------- settings ----------
// Everyone sets these on the board's Settings page (http://weather.local/setup). The values below are
// only the starting defaults; a private secrets.h or private.ini can change them for your own builds.
#ifndef WIFI_NAME
#define WIFI_NAME ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#ifndef WU_STATION_ID
#define WU_STATION_ID ""
#endif
#ifndef WU_STATION_KEY
#define WU_STATION_KEY ""
#endif
#ifndef ELEVATION_FT
#define ELEVATION_FT 0
#endif
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""  // wireless updates stay off unless a password is set
#endif
#ifndef DEVICE_NAME
#define DEVICE_NAME "weather"
#endif
#ifndef DEF_STATION
#define DEF_STATION 1  // Davis ships transmitters set to ID 1
#endif
#ifndef DEF_LAT
#define DEF_LAT NAN
#endif
#ifndef DEF_LON
#define DEF_LON NAN
#endif
#ifndef DEF_TZ
#define DEF_TZ "EST5EDT,M3.2.0,M11.1.0"
#endif
#ifndef DEF_RAIN_BASE
#define DEF_RAIN_BASE 0
#endif
#define FW_VERSION "1.2.0"
static const char *SETUP_AP = "Weather-Setup";  // Wi-Fi network the board makes when it needs setting up

struct Config {
  String ssid, pass, wuId, wuKey, host, tz;
  int stn;
  float lat, lon, elevFt, rainBase;
} cfg;
static const uint32_t WU_EVERY_MS = 5000;      // Weather Underground RapidFire interval
static const float FREQ_OFFSET_MHZ = 0.0;      // fine-tune if this board's crystal is off
static const bool LOG_PACKETS = true;          // print each packet on the USB serial port

// ---------- LilyGO T3 V1.6.1 pins ----------
#define OLED_SDA 21
#define OLED_SCL 22
#define LORA_SCK 5
#define LORA_MISO 19
#define LORA_MOSI 27
#define LORA_CS 18
#define LORA_RST 23
#define LORA_DIO0 26
#define LORA_DIO1 33
#define LED_PIN 25

// US channels in Davis hop order (MHz)
static const float FREQ_US[51] = {
  911.38725, 902.35575, 911.88900, 922.92750, 914.89950, 906.36975, 925.93800, 918.41175,
  908.87850, 920.41875, 913.39425, 903.86100, 916.90650, 924.43275, 910.38375, 904.86450,
  915.90300, 921.42225, 907.37325, 926.94150, 912.89250, 903.35925, 917.40825, 923.42925,
  909.38025, 926.43975, 905.86800, 914.39775, 919.41525, 924.93450, 902.85750, 910.88550,
  921.92400, 915.40125, 906.87150, 917.91000, 927.44325, 920.92050, 908.37675, 912.39075,
  918.91350, 904.36275, 923.93100, 916.40475, 909.88200, 919.91700, 905.36625, 922.42575,
  907.87500, 913.89600, 925.43625};
static const uint8_t NCHAN = 51;

// Station n (bits value = ID-1) transmits every (41+n)/16 seconds
uint32_t INTERVAL_US = 0;  // set in setup() from the transmitter ID
static const uint32_t LATE_US = 8000;            // grace before we call a packet missed
static const uint16_t RESYNC_AFTER = 50;         // misses in a row before searching again
static const uint32_t SEARCH_DWELL_MS = 155000;  // the ISS visits every channel within ~150 s
static const int WIND_N = 204;                   // ~10 minutes of packets
static const int HN = 96;                        // 24 hours of 15-minute history

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);
SX1276 radio = new Module(LORA_CS, LORA_DIO0, LORA_RST, LORA_DIO1);
Adafruit_BME280 bme;
WebServer server(80);
Preferences prefs;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// ---------- radio state ----------
volatile bool gotPacket = false;
volatile uint32_t rxMicros = 0;
bool locked = false;
uint8_t chan = 0;
uint32_t lastRx = 0, searchSince = 0;
uint16_t missRow = 0;
uint32_t good = 0, missed = 0;
float peakRssi = -200;
uint8_t sigRing[100];
int sigPos = 0, sigN = 0;

// ---------- weather (shared with the network task; guarded by mux) ----------
struct Weather {
  float tempF = NAN, hum = NAN, rainRate = 0, rssi = 0;
  int windMph = -1, windDir = -1, issGust = -1, peakToday = 0;
  bool battLow = false;
  uint32_t updated = 0;  // millis() of the last good packet
  float inT = NAN, inH = NAN, baro = NAN;
  uint32_t totalTips = 0, dayStartTips = 0, yearStartTips = 0, hourAgoTips = 0;
  bool yearReset = false;
  int sig = 0;
  uint8_t wS[WIND_N]; int16_t wD[WIND_N]; int wPos = 0, wN = 0;
  float hT[HN], hW[HN], hG[HN], hR[HN], hP[HN], hI[HN]; uint32_t hTime[HN]; int hHead = 0, hN = 0;
} wx;
int lastRainCount = -1;
bool peakMoved = false;
float windSum = 0; int windCnt = 0; float slotGust = 0;  // average and strongest gust in the current 15 minutes
bool bmeOk = false;
uint32_t indoorAt = 0;  // millis() of the last reading from a wireless indoor sensor (0 = none)
volatile bool wifiUp = false;
char wuStatus[48] = "starting";  // fixed buffer: read by the screen code on the other core
void setWU(const String &m) {
  char t[48]; size_t k = 0;
  for (unsigned i = 0; i < m.length() && k < sizeof t - 1; i++) { char c = m[i]; if (c >= 32 && c < 127 && c != '"' && c != '\\' && c != '<' && c != '>') t[k++] = c; }
  t[k] = 0; memcpy(wuStatus, t, sizeof t);
}
String pageErr = "";

void IRAM_ATTR onPacket() { rxMicros = micros(); gotPacket = true; }

uint8_t rev(uint8_t x) {
  x = (x & 0xF0) >> 4 | (x & 0x0F) << 4;
  x = (x & 0xCC) >> 2 | (x & 0x33) << 2;
  return (x & 0xAA) >> 1 | (x & 0x55) << 1;
}

uint16_t crc16(const uint8_t *b, int n) {
  uint16_t c = 0;
  while (n--) {
    c ^= (uint16_t)(*b++) << 8;
    for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1;
  }
  return c;
}

void tune(uint8_t c) {
  chan = c % NCHAN;
  peakRssi = -200;
  radio.standby();
  radio.setFrequency(FREQ_US[chan] + FREQ_OFFSET_MHZ);
  radio.startReceive();
}

void noteSignal(bool ok) {
  sigRing[sigPos] = ok; sigPos = (sigPos + 1) % 100; if (sigN < 100) sigN++;
  int s = 0; for (int i = 0; i < sigN; i++) s += sigRing[i];
  wx.sig = sigN ? s * 100 / sigN : 0;
}

const char *compass(int d) {
  static const char *n[] = {"N","NNE","NE","ENE","E","ESE","SE","SSE","S","SSW","SW","WSW","W","WNW","NW","NNW"};
  return n[((d * 16 + 180) / 360) % 16];
}

float dewF(float t, float h) {
  float c = (t - 32) / 1.8, a = 17.625, b = 243.04, g = log(h / 100) + a * c / (b + c);
  return b * g / (a - g) * 1.8 + 32;
}

bool timeOk() { return time(nullptr) > 1700000000; }

// Decode one packet into wx. Returns true if the rain counter moved.
bool decode(const uint8_t *p) {
  bool rainMoved = false;
  uint8_t type = p[0] >> 4;
  portENTER_CRITICAL(&mux);
  wx.battLow = p[0] & 0x08;
  wx.windMph = p[1];
  if (p[2]) wx.windDir = 9 + (int)lround((p[2] - 1) * 342.0 / 255.0);
  wx.wS[wx.wPos] = p[1]; wx.wD[wx.wPos] = wx.windDir; wx.wPos = (wx.wPos + 1) % WIND_N;
  if (wx.wN < WIND_N) wx.wN++;
  if (p[1] > wx.peakToday) { wx.peakToday = p[1]; peakMoved = true; }
  switch (type) {
    case 0x8:  // temperature, signed, tenths of a degree F
      if (p[3] != 0xFF) wx.tempF = (int16_t)((p[3] << 8) | p[4]) / 160.0;
      break;
    case 0xA: {  // humidity, tenths of a percent
      int v = ((p[4] >> 4) << 8) | p[3];
      if (v) wx.hum = v / 10.0;
      break;
    }
    case 0x9:  // highest wind in the last 10 minutes
      wx.issGust = p[3];
      break;
    case 0xE:  // rain bucket counter, 0-127, one tip = 0.01 in
      if (p[3] != 0x80) {
        int c = p[3] & 0x7F;
        if (lastRainCount >= 0) {
          int d = (c - lastRainCount + 128) % 128;
          if (d > 0 && d < 50) wx.totalTips += d;  // a jump of 50+ tips is a counter reset, not rain
          if (d > 0) rainMoved = true;              // save the new counter either way
        }
        lastRainCount = c;
      }
      break;
    case 0x5: {  // seconds between bucket tips
      int v = ((p[4] & 0x30) << 4) | p[3];
      if (v == 0x3FF) { wx.rainRate = 0; break; }
      if ((p[4] & 0x40) == 0) v >>= 4;  // heavy rain uses finer steps
      wx.rainRate = 36.0 / (v > 0 ? v : 1);
      break;
    }
  }
  wx.updated = millis();
  portEXIT_CRITICAL(&mux);
  windSum += p[1]; windCnt++; if (p[1] > slotGust) slotGust = p[1];
  return rainMoved;
}

void saveRain() {
  prefs.putUInt("tot", wx.totalTips);
  prefs.putUInt("dayS", wx.dayStartTips);
  prefs.putUInt("yrS", wx.yearStartTips);
  prefs.putBool("yrR", wx.yearReset);
  prefs.putInt("rc", lastRainCount);  // the outdoor unit's counter: rain that falls during a restart still counts
}

// The 24-hour history is saved every 15 minutes, so restarts and updates don't wipe the chart
struct HistSave { float t[HN], w[HN], r[HN], p[HN], i[HN]; uint32_t time[HN]; int head, n; };
void saveHist() {
  static HistSave h;
  portENTER_CRITICAL(&mux);
  memcpy(h.t, wx.hT, sizeof h.t); memcpy(h.w, wx.hW, sizeof h.w); memcpy(h.r, wx.hR, sizeof h.r);
  memcpy(h.p, wx.hP, sizeof h.p); memcpy(h.i, wx.hI, sizeof h.i); memcpy(h.time, wx.hTime, sizeof h.time);
  h.head = wx.hHead; h.n = wx.hN;
  portEXIT_CRITICAL(&mux);
  prefs.putBytes("hist", &h, sizeof h);
  static float g[HN];
  portENTER_CRITICAL(&mux); memcpy(g, wx.hG, sizeof g); portEXIT_CRITICAL(&mux);
  prefs.putBytes("histg", g, sizeof g);  // gusts kept apart, so history saved before gusts existed still loads
}
void loadHist() {
  static HistSave h;
  for (int k = 0; k < HN; k++) wx.hG[k] = NAN;
  if (prefs.getBytesLength("histg") == sizeof wx.hG) prefs.getBytes("histg", wx.hG, sizeof wx.hG);
  if (prefs.getBytesLength("hist") != sizeof h || prefs.getBytes("hist", &h, sizeof h) != sizeof h) return;
  if (h.n < 0 || h.n > HN || h.head < 0 || h.head >= HN) return;
  memcpy(wx.hT, h.t, sizeof h.t); memcpy(wx.hW, h.w, sizeof h.w); memcpy(wx.hR, h.r, sizeof h.r);
  memcpy(wx.hP, h.p, sizeof h.p); memcpy(wx.hI, h.i, sizeof h.i); memcpy(wx.hTime, h.time, sizeof h.time);
  wx.hHead = h.head; wx.hN = h.n;
}

void handlePacket() {
  uint8_t raw[10];
  int st = radio.readData(raw, 10);  // read first: the packet buffer must not be disturbed
  float rssi = peakRssi;
  peakRssi = -200;
  uint32_t t = rxMicros;
  if (st != RADIOLIB_ERR_NONE) { radio.startReceive(); return; }
  uint8_t p[10];
  for (int i = 0; i < 10; i++) p[i] = rev(raw[i]);
  uint16_t got = (p[6] << 8) | p[7];
  if (got == 0 || crc16(p, 6) != got) { radio.startReceive(); return; }  // radio noise
  uint8_t id = (p[0] & 7) + 1;
  if (id != cfg.stn) { radio.startReceive(); return; }
  if (decode(p)) saveRain();
  if (peakMoved) { peakMoved = false; prefs.putUChar("pk", wx.peakToday); }
  wx.rssi = rssi;
  if (LOG_PACKETS) {
    Serial.printf("ch%02u %6.1fdBm", chan, rssi);
    for (int i = 0; i < 8; i++) Serial.printf(" %02X", p[i]);
    Serial.printf("  %.1fF %.0f%% wind %d %d\n", wx.tempF, wx.hum, wx.windMph, wx.windDir);
  }
  good++;
  noteSignal(true);
  missRow = 0;
  locked = true;
  lastRx = t;
  digitalWrite(LED_PIN, HIGH);
  tune(chan + 1);
}

// ---------- once-a-second housekeeping: indoor sensor, midnight, rain hour, history ----------
uint32_t minuteTips[60]; int minPos = 0, minN = 0;

// Indoor reading in Celsius, percent and pascals (station pressure); stores F and sea-level inHg.
void setIndoor(float c, float h, float pa) {
  float elevM = cfg.elevFt * 0.3048;
  float tOut = isnan(wx.tempF) ? 15.0 : (wx.tempF - 32) / 1.8;
  float sea = pa * pow(1 - 0.0065 * elevM / (tOut + 0.0065 * elevM + 273.15), -5.257);
  portENTER_CRITICAL(&mux);
  wx.inT = c * 1.8 + 32; wx.inH = h; wx.baro = sea / 3386.39;
  portEXIT_CRITICAL(&mux);
}

void housekeeping() {
  static uint32_t lastSec = 0, lastBme = 0, lastMin = 0, lastSlot = 0;
  static int lastDay = -1, lastYear = -1;
  if (millis() - lastSec < 1000) return;
  lastSec = millis();

  if (bmeOk && millis() - lastBme > 10000) {
    lastBme = millis();
    if (bme.takeForcedMeasurement()) {
      setIndoor(bme.readTemperature(), bme.readHumidity(), bme.readPressure());
    }
  }
  if (indoorAt && millis() - indoorAt > 600000) {  // wireless indoor sensor silent for 10 minutes
    indoorAt = 0;
    portENTER_CRITICAL(&mux);
    wx.inT = wx.inH = wx.baro = NAN;
    portEXIT_CRITICAL(&mux);
  }

  if (millis() - lastMin >= 60000 || minN == 0) {  // rain in the last hour
    lastMin = millis();
    minuteTips[minPos] = wx.totalTips; minPos = (minPos + 1) % 60; if (minN < 60) minN++;
    wx.hourAgoTips = minuteTips[minN < 60 ? 0 : minPos];
  }

  if (!timeOk()) return;
  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);
  int dayKey = (lt.tm_year + 1900) * 10000 + (lt.tm_mon + 1) * 100 + lt.tm_mday;
  if (lastDay < 0) {  // first time we know the date: keep today's stored rain, or start a new day
    lastDay = prefs.getInt("day", 0);
    lastYear = prefs.getInt("year", 0);
    if (wx.hN && (uint32_t)now - wx.hTime[(wx.hHead - 1 + HN) % HN] > 86400) {  // saved history is over a day old
      portENTER_CRITICAL(&mux); wx.hN = 0; wx.hHead = 0; portEXIT_CRITICAL(&mux);
    }
  }
  if (dayKey != lastDay) {
    portENTER_CRITICAL(&mux);
    wx.dayStartTips = wx.totalTips; wx.peakToday = 0;
    if (lastYear != 0 && lt.tm_year + 1900 != lastYear) { wx.yearStartTips = wx.totalTips; wx.yearReset = true; }
    portEXIT_CRITICAL(&mux);
    lastDay = dayKey; lastYear = lt.tm_year + 1900;
    prefs.putInt("day", lastDay); prefs.putInt("year", lastYear);
    prefs.putUChar("pk", 0);
    saveRain();
  }

  uint32_t slot = now / 900;  // 15-minute history
  if (lastSlot == 0 && wx.hN) lastSlot = wx.hTime[(wx.hHead - 1 + HN) % HN] / 900;  // restored: carry on from it
  if (slot != lastSlot && !isnan(wx.tempF)) {
    lastSlot = slot;
    portENTER_CRITICAL(&mux);
    int i = wx.hHead;
    wx.hTime[i] = now; wx.hT[i] = wx.tempF;
    wx.hW[i] = windCnt ? windSum / windCnt : max(wx.windMph, 0);
    wx.hG[i] = windCnt ? slotGust : NAN;
    wx.hR[i] = wx.totalTips / 100.0; wx.hP[i] = wx.baro; wx.hI[i] = wx.inT;
    wx.hHead = (i + 1) % HN; if (wx.hN < HN) wx.hN++;
    portEXIT_CRITICAL(&mux);
    windSum = 0; windCnt = 0; slotGust = 0;
    saveHist();
  }
}

// ---------- settings storage and the Settings page ----------
Preferences pc;
DNSServer dns;
bool apOn = false;

float yearRain() { return (wx.yearReset ? 0 : cfg.rainBase) + (wx.totalTips - wx.yearStartTips) / 100.0; }
bool configured(const char *s) { return strstr(s, "type your") == nullptr && strlen(s) > 0; }
bool setupNeeded() { return !configured(cfg.ssid.c_str()) || isnan(cfg.lat) || isnan(cfg.lon); }
String clean(const char *s) { return configured(s) ? String(s) : String(""); }

void loadConfig() {
  pc.begin("cfg", true);
  cfg.ssid = pc.getString("ssid", clean(WIFI_NAME));
  cfg.pass = pc.getString("pass", clean(WIFI_PASSWORD));
  cfg.wuId = pc.getString("wuId", clean(WU_STATION_ID));
  cfg.wuKey = pc.getString("wuKey", clean(WU_STATION_KEY));
  cfg.host = pc.getString("host", DEVICE_NAME);
  cfg.tz = pc.getString("tz", DEF_TZ);
  cfg.stn = pc.getInt("stn", DEF_STATION);
  cfg.lat = pc.getFloat("lat", DEF_LAT);
  cfg.lon = pc.getFloat("lon", DEF_LON);
  cfg.elevFt = pc.getFloat("elev", ELEVATION_FT);
  cfg.rainBase = pc.getFloat("rainB", DEF_RAIN_BASE);
  pc.end();
  if (cfg.stn < 1 || cfg.stn > 8) cfg.stn = 1;
}

String urlEnc(const String &v) {
  String o; const char *h = "0123456789ABCDEF";
  for (unsigned i = 0; i < v.length(); i++) {
    char c = v[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') o += c;
    else { o += '%'; o += h[(c >> 4) & 15]; o += h[c & 15]; }
  }
  return o;
}

String esc(const String &v) {
  String o;
  for (unsigned i = 0; i < v.length(); i++) {
    char c = v[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else o += c;
  }
  return o;
}

static const char *TZS[][2] = {
  {"EST5EDT,M3.2.0,M11.1.0", "Eastern"}, {"CST6CDT,M3.2.0,M11.1.0", "Central"},
  {"MST7MDT,M3.2.0,M11.1.0", "Mountain"}, {"MST7", "Arizona (no daylight saving)"},
  {"PST8PDT,M3.2.0,M11.1.0", "Pacific"}, {"AKST9AKDT,M3.2.0,M11.1.0", "Alaska"},
  {"HST10", "Hawaii"}};

static const char SETUP_CSS[] PROGMEM = R"CSS(
body{margin:0;font:17px/1.45 -apple-system,system-ui,sans-serif;background:#0f2a4a;color:#fff}
main{max-width:560px;margin:0 auto;padding:22px 18px 40px}
h1{font-size:26px;margin:4px 0 4px}h2{font-size:18px;margin:26px 0 6px;color:#ffd27a}
p.lead{color:#c9d6e6;margin:0 0 8px}
label{display:block;margin:14px 0 4px;font-weight:600}
small{display:block;color:#b8c7da;font-weight:400;margin-top:2px}
input,select{width:100%;box-sizing:border-box;font:inherit;font-size:18px;padding:11px 12px;border-radius:10px;border:1px solid #6d86a6;background:#fff;color:#111}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}
button{margin-top:26px;width:100%;font:inherit;font-size:19px;font-weight:700;padding:14px;border:0;border-radius:12px;background:#ffc65c;color:#1b1b1b}
a{color:#9fd0ff}
)CSS";

void handleSetup() {
  String h;
  h.reserve(6500);
  h += F("<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>Weather receiver settings</title><style>");
  h += FPSTR(SETUP_CSS);
  h += F("</style></head><body><main><h1>Weather receiver settings</h1><p class=\"lead\">Fill these in once. The receiver restarts after you save.</p><form method=\"post\" action=\"/save\">");
  h += F("<h2>Home Wi-Fi</h2><label>Wi-Fi network name<small>The receiver needs 2.4 GHz Wi-Fi. If your router lists a network ending in 5G, choose the other one.</small></label><input name=\"ssid\" autocomplete=\"off\" autocapitalize=\"none\" value=\"");
  h += esc(cfg.ssid);
  h += F("\" required><label>Wi-Fi password<small>");
  h += cfg.pass.length() ? F("Saved. Leave blank to keep it.") : F("Leave blank if your Wi-Fi has no password.");
  h += F("</small></label><input name=\"pass\" type=\"password\" autocomplete=\"off\">");
  h += F("<h2>Your Davis station</h2><label>Transmitter ID<small>The station number on your old console, or the DIP switches inside the outdoor unit. Davis ships them set to 1.</small></label><select name=\"stn\">");
  for (int i = 1; i <= 8; i++) { h += "<option"; if (i == cfg.stn) h += " selected"; h += ">" + String(i) + "</option>"; }
  h += F("</select><h2>Location</h2><p class=\"lead\">Used for sunrise, sunset and the National Weather Service forecast. Two decimal places (about half a mile) is plenty, so you don't need your exact address. In Google Maps, long-press near your home to see the numbers.</p><div class=\"row\"><div><label>Latitude</label><input name=\"lat\" inputmode=\"decimal\" placeholder=\"35.78\" required value=\"");
  if (!isnan(cfg.lat)) h += String(cfg.lat, 2);
  h += F("\"></div><div><label>Longitude</label><input name=\"lon\" inputmode=\"decimal\" placeholder=\"-78.64\" required value=\"");
  if (!isnan(cfg.lon)) h += String(cfg.lon, 2);
  h += F("\"></div></div><label>Elevation, in feet<small>Weather Underground shows it when you register your station. Used only with the optional indoor barometer.</small></label><input name=\"elev\" inputmode=\"decimal\" value=\"");
  h += String(cfg.elevFt, 0);
  h += F("\"><label>Time zone</label><select name=\"tz\">");
  for (auto &z : TZS) { h += "<option value=\"" + String(z[0]) + "\""; if (cfg.tz == z[0]) h += " selected"; h += ">" + String(z[1]) + "</option>"; }
  h += F("</select><h2>Weather Underground (optional)</h2><p class=\"lead\">Register a personal weather station at wunderground.com, under My Devices, to see your readings on your phone anywhere.</p><label>Station ID</label><input name=\"wuId\" autocapitalize=\"characters\" autocomplete=\"off\" placeholder=\"KNCRALEI123\" value=\"");
  h += esc(cfg.wuId);
  h += F("\"><label>Station Key<small>");
  h += cfg.wuKey.length() ? F("Saved. Leave blank to keep it.") : F("A short password Weather Underground gives you.");
  h += F("</small></label><input name=\"wuKey\" type=\"password\" autocomplete=\"off\"><h2>Display</h2><label>Rain so far this year, in inches<small>Copy it from your old console when you first set up, so the yearly total starts in the right place. Change it only to correct the total.</small></label><input name=\"rainB\" inputmode=\"decimal\" value=\"");
  h += String(yearRain(), 2);
  h += F("\"><label>Receiver name<small>Your display's address becomes this name followed by .local. Letters, numbers and dashes only.</small></label><input name=\"host\" autocapitalize=\"none\" pattern=\"[A-Za-z0-9-]{1,24}\" value=\"");
  h += esc(cfg.host);
  h += F("\"><button type=\"submit\">Save and restart</button></form><p class=\"lead\" style=\"margin-top:22px;font-size:14px\">Software version " FW_VERSION "</p></main></body></html>");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", h);
}

void handleSave() {
  auto num = [](const String &v, float d) { String t = v; t.trim(); return t.length() ? t.toFloat() : d; };
  pc.begin("cfg", false);
  String v = server.arg("ssid"); v.trim(); if (v.length()) pc.putString("ssid", v);
  if (server.arg("pass").length()) pc.putString("pass", server.arg("pass"));
  int stn = server.arg("stn").toInt(); if (stn >= 1 && stn <= 8) pc.putInt("stn", stn);
  float lat = num(server.arg("lat"), NAN), lon = num(server.arg("lon"), NAN);
  if (lat >= -90 && lat <= 90) pc.putFloat("lat", lat);
  if (lon >= -180 && lon <= 180) pc.putFloat("lon", lon);
  pc.putFloat("elev", num(server.arg("elev"), 0));
  for (auto &z : TZS) if (server.arg("tz") == z[0]) pc.putString("tz", z[0]);
  v = server.arg("wuId"); v.trim(); v.toUpperCase(); pc.putString("wuId", v);
  if (server.arg("wuKey").length()) { String k = server.arg("wuKey"); k.trim(); pc.putString("wuKey", k); }
  float yr = num(server.arg("rainB"), yearRain());
  if (fabs(yr - yearRain()) > 0.004) {  // changed: the yearly total becomes this number, counting on from now
    pc.putFloat("rainB", yr);
    portENTER_CRITICAL(&mux);
    wx.yearStartTips = wx.totalTips; wx.yearReset = false;
    portEXIT_CRITICAL(&mux);
    prefs.putUInt("yrS", wx.yearStartTips);
    prefs.putBool("yrR", false);
  }
  v = server.arg("host"); v.trim(); v.toLowerCase();
  bool okName = v.length() > 0 && v.length() <= 24;
  for (unsigned i = 0; i < v.length(); i++) if (!isalnum((unsigned char)v[i]) && v[i] != '-') okName = false;
  if (okName) pc.putString("host", v);
  String host = okName ? v : cfg.host;
  pc.end();
  String h = F("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><style>");
  h += FPSTR(SETUP_CSS);
  h += F("</style></head><body><main><h1>Saved</h1><p class=\"lead\">The receiver is restarting and joining your home Wi-Fi. Reconnect this phone or tablet to your home Wi-Fi, wait about a minute, then open <b>http://");
  h += host;
  h += F(".local</b></p><p class=\"lead\">It can take up to 3 minutes after that to pick up your outdoor station.</p></main></body></html>");
  server.send(200, "text/html", h);
  delay(1500);
  ESP.restart();
}

// ---------- network ----------
String num(float v, int dec) { return isnan(v) ? String("null") : String(v, dec); }

void handleData() {
  static Weather s;  // static: too big for the task stack
  portENTER_CRITICAL(&mux);
  memcpy(&s, &wx, sizeof(Weather));
  portEXIT_CRITICAL(&mux);
  int n = 0, gust = max(s.issGust, 0); float sum = 0;
  for (int i = 0; i < s.wN; i++) { sum += s.wS[i]; if (s.wS[i] > gust) gust = s.wS[i]; n++; }
  float avg = n ? sum / n : NAN;
  float year = yearRain();
  String j;
  j.reserve(7000);
  j += "{\"age\":" + String(s.updated ? millis() - s.updated : 999999999UL);
  j += ",\"v\":\"" PAGE_ID "\"";
  j += ",\"locked\":" + String(locked ? "true" : "false");
  j += ",\"stn\":" + String(cfg.stn) + ",\"lat\":" + num(cfg.lat, 3) + ",\"lon\":" + num(cfg.lon, 3);
  j += ",\"name\":\"" + cfg.host + "\",\"setup\":" + String(setupNeeded() ? "true" : "false");
  j += ",\"t\":" + num(s.tempF, 1) + ",\"h\":" + num(s.hum, 1);
  j += ",\"w\":" + String(max(s.windMph, 0)) + ",\"d\":" + String(s.windDir);
  j += ",\"avg\":" + num(avg, 1) + ",\"g\":" + String(gust) + ",\"peak\":" + String(max(s.peakToday, gust));
  j += ",\"rr\":" + num(s.rainRate, 2) + ",\"rd\":" + num((s.totalTips - s.dayStartTips) / 100.0, 2);
  j += ",\"rh\":" + num((s.totalTips - s.hourAgoTips) / 100.0, 2) + ",\"ry\":" + num(year, 2) + ",\"rt\":" + num(s.totalTips / 100.0, 2);
  j += ",\"p\":" + num(s.baro, 2) + ",\"ti\":" + num(s.inT, 1) + ",\"hi\":" + num(s.inH, 0);
  j += ",\"batt\":" + String(s.battLow ? 1 : 0) + ",\"sig\":" + String(s.sig) + ",\"rssi\":" + num(s.rssi, 0);
  j += ",\"bme\":" + String(bmeOk || indoorAt ? "true" : "false") + ",\"wu\":\"" + String(wuStatus) + "\"";
  j += ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"heapMin\":" + String(ESP.getMinFreeHeap());
  j += ",\"dirs\":[";
  for (int k = 0, c = 0; k < s.wN && c < 120; k++, c++) {
    int i = (s.wPos - 1 - k + WIND_N) % WIND_N;
    if (c) j += ","; j += String(s.wD[i]);
  }
  j += "],\"hist\":{";
  const char *names[] = {"time", "t", "w", "r", "p", "i", "g"};
  for (int a = 0; a < 7; a++) {
    if (a) j += ",";
    j += "\""; j += names[a]; j += "\":[";
    for (int k = 0; k < s.hN; k++) {
      int i = (s.hHead - s.hN + k + HN) % HN;
      if (k) j += ",";
      if (a == 0) j += String(s.hTime[i]);
      else { float v = a == 1 ? s.hT[i] : a == 2 ? s.hW[i] : a == 3 ? s.hR[i] : a == 4 ? s.hP[i] : a == 5 ? s.hI[i] : s.hG[i]; j += num(v, a == 4 || a == 3 ? 2 : 1); }
    }
    j += "]";
  }
  j += "}}";
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", j);
}

void handlePage() {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html", (const char *)PAGE_GZ, PAGE_GZ_LEN);
}

void uploadWU() {
  if (!configured(cfg.wuId.c_str()) || !configured(cfg.wuKey.c_str())) { setWU("not set up"); return; }
  Weather &s = wx;  // read a few fields; small races here are harmless
  if (isnan(s.tempF) || millis() - s.updated > 60000) { setWU("waiting for data"); return; }
  int gust = max(s.issGust, 0);
  for (int i = 0; i < s.wN; i++) if (s.wS[i] > gust) gust = s.wS[i];
  String u = "https://rtupdate.wunderground.com/weatherstation/updateweatherstation.php?ID=";
  u += urlEnc(cfg.wuId); u += "&PASSWORD="; u += urlEnc(cfg.wuKey);
  u += "&dateutc=now&action=updateraw&realtime=1&rtfreq=5&softwaretype=DavisLoRaReceiver";
  u += "&tempf=" + String(s.tempF, 1);
  if (!isnan(s.hum)) { u += "&humidity=" + String(s.hum, 0); u += "&dewptf=" + String(dewF(s.tempF, s.hum), 1); }
  u += "&windspeedmph=" + String(max(s.windMph, 0)) + "&windgustmph=" + String(gust);
  if (s.windDir >= 0) u += "&winddir=" + String(s.windDir);
  u += "&rainin=" + String((s.totalTips - s.hourAgoTips) / 100.0, 2);
  if (timeOk()) u += "&dailyrainin=" + String((s.totalTips - s.dayStartTips) / 100.0, 2);
  if (!isnan(s.baro)) u += "&baromin=" + String(s.baro, 2);
  if (!isnan(s.inT)) u += "&indoortempf=" + String(s.inT, 1) + "&indoorhumidity=" + String(s.inH, 0);
  static WiFiClientSecure client;  // kept between uploads so the secure connection can be reused
  static HTTPClient http;
  static bool once = false;
  if (!once) { once = true; client.setInsecure(); http.setReuse(true); http.setTimeout(4000); }  // certificate not checked
  if (!http.begin(client, u)) { setWU("could not connect"); return; }
  int code = http.GET();
  String r = code > 0 ? http.getString() : http.errorToString(code);
  http.end();
  r.trim();
  setWU((code == 200 && r.indexOf("success") >= 0) ? String("ok") : "error: " + r.substring(0, 40));
}

// Uploads run in their own task, so a slow Weather Underground never holds up the display
void wuTask(void *) {
  uint32_t lastWU = 0;
  for (;;) {
    if (wifiUp && millis() - lastWU >= WU_EVERY_MS) { lastWU = millis(); uploadWU(); }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void startAP() {
  if (apOn) return;
  WiFi.mode(configured(cfg.ssid.c_str()) ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(SETUP_AP);
  dns.start(53, "*", WiFi.softAPIP());
  apOn = true;
  Serial.printf("Setup hotspot on: join \"%s\" and open http://%s/setup\n", SETUP_AP, WiFi.softAPIP().toString().c_str());
}

void netTask(void *) {
  server.on("/", []() {
    if (setupNeeded()) { server.sendHeader("Location", "/setup"); server.send(302); return; }
    handlePage();
  });
  server.on("/data.json", handleData);
  server.on("/indoor", []() {  // the wireless indoor sensor reports here about once a minute
    float c = server.arg("t").toFloat(), h = server.arg("h").toFloat(), pa = server.arg("pa").toFloat();
    if (bmeOk || c < -20 || c > 60 || h < 0 || h > 100 || pa < 80000 || pa > 110000) { server.send(400, "text/plain", "bad"); return; }
    setIndoor(c, h, pa);
    indoorAt = millis(); if (!indoorAt) indoorAt = 1;
    server.send(204);
  });
  server.on("/setup", HTTP_GET, handleSetup);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/err", []() { pageErr = server.arg("m").substring(0, 400); Serial.println("PAGE ERROR: " + pageErr); server.send(204); });
  server.on("/err.txt", []() { server.send(200, "text/plain", pageErr); });
  server.onNotFound([]() {  // phones check a web page when joining the setup hotspot: send them to Settings
    if (apOn) { server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/setup"); server.send(302); }
    else server.send(404, "text/plain", "Not found");
  });

  configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.nist.gov");
  if (configured(cfg.ssid.c_str())) {
    WiFi.setHostname(cfg.host.c_str());  // before mode(), or the router never sees the name
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // Wi-Fi power saving makes the board miss name lookups and answer slowly
    WiFi.setAutoReconnect(true);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  } else {
    setWU("Wi-Fi not set up");
    startAP();
  }
  server.begin();
  xTaskCreatePinnedToCore(wuTask, "wu", 10240, nullptr, 1, nullptr, 0);

  bool started = false;
  uint32_t since = millis();
  for (;;) {
    wifiUp = WiFi.status() == WL_CONNECTED;
    if (wifiUp && !started) {
      WiFi.enableIpV6();  // lets name.local answer IPv6 lookups too, instead of making devices wait 5 s
      MDNS.begin(cfg.host.c_str());
      MDNS.addService("http", "tcp", 80);
      MDNS.addService("weatherrx", "tcp", 80);  // lets the indoor sensor find this receiver by itself
      if (strlen(OTA_PASSWORD)) {
        ArduinoOTA.setHostname(cfg.host.c_str());
        ArduinoOTA.setPassword(OTA_PASSWORD);
        ArduinoOTA.setMdnsEnabled(false);  // mDNS is already running
        ArduinoOTA.onStart([]() { radio.standby(); });
        ArduinoOTA.onError([](ota_error_t) { ESP.restart(); });
        ArduinoOTA.begin();
      }
      started = true;
      Serial.printf("Wi-Fi connected: http://%s.local  (http://%s)\n", cfg.host.c_str(), WiFi.localIP().toString().c_str());
    }
    // Can't reach the home Wi-Fi for 3 minutes (new router, changed password): offer the setup hotspot too
    if (!wifiUp && !started && !apOn && millis() - since > 180000) startAP();
    if (apOn && wifiUp && millis() - since > 60000) {  // home Wi-Fi is back: close the open setup hotspot
      dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); apOn = false;
      Serial.println("Home Wi-Fi connected, setup hotspot off");
    }
    if (apOn) dns.processNextRequest();
    server.handleClient();
    if (started && strlen(OTA_PASSWORD)) ArduinoOTA.handle();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ---------- small screen ----------
void show() {
  char s[48];
  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tr);
  bool alt = (millis() / 4000) % 2;
  if (apOn && !wifiUp) {  // needs setting up: tell the person what to do
    oled.drawStr(0, 11, "Setup needed");
    oled.drawStr(0, 28, "On your phone, join");
    oled.drawStr(0, 41, "Wi-Fi: Weather-Setup");
    oled.drawStr(0, 58, alt ? "Settings page opens" : "or go to 192.168.4.1");
    oled.sendBuffer();
    return;
  }
  if (!locked) {
    oled.drawStr(0, 11, "Davis receiver");
    snprintf(s, sizeof s, "Looking for station %d", cfg.stn);
    oled.drawStr(0, 30, s);
    snprintf(s, sizeof s, "Channel %u of 51", chan + 1);
    oled.drawStr(0, 44, s);
    if (alt && wifiUp) snprintf(s, sizeof s, "%s.local", cfg.host.c_str());
    else snprintf(s, sizeof s, "Next channel in %lus", (unsigned long)((SEARCH_DWELL_MS - (millis() - searchSince)) / 1000));
    oled.drawStr(0, 58, s);
  } else {
    snprintf(s, sizeof s, "Stn %d  %.0fdBm  %s", cfg.stn, wx.rssi, wx.battLow ? "BATT LOW" : "batt ok");
    oled.drawStr(0, 10, s);
    oled.setFont(u8g2_font_helvB18_tf);
    if (isnan(wx.tempF)) snprintf(s, sizeof s, "--.-\xb0");
    else snprintf(s, sizeof s, "%.1f\xb0", wx.tempF);
    oled.drawStr(0, 34, s);
    oled.setFont(u8g2_font_helvB12_tr);
    if (!isnan(wx.hum)) { snprintf(s, sizeof s, "%.0f%%", wx.hum); oled.drawStr(92, 32, s); }
    oled.setFont(u8g2_font_6x12_tr);
    if (wx.windDir >= 0) snprintf(s, sizeof s, "Wind %d mph %s %d", wx.windMph, compass(wx.windDir), wx.windDir);
    else snprintf(s, sizeof s, "Wind %d mph", wx.windMph);
    oled.drawStr(0, 48, s);
    int ph = (millis() / 4000) % 3;
    if (ph == 1) snprintf(s, sizeof s, "%s  WU %.10s", wifiUp ? "Wi-Fi ok" : "Wi-Fi --", wuStatus);
    else if (ph == 2 && wifiUp) snprintf(s, sizeof s, "%s", WiFi.localIP().toString().c_str());
    else snprintf(s, sizeof s, "Rain %.2fin  signal %d%%", (wx.totalTips - wx.dayStartTips) / 100.0, wx.sig);
    oled.drawStr(0, 62, s);
  }
  oled.sendBuffer();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  oled.begin();
  bmeOk = bme.begin(0x76) || bme.begin(0x77);
  if (bmeOk) bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1,
                             Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1,
                             Adafruit_BME280::FILTER_OFF);
  loadConfig();
  INTERVAL_US = (41UL + (cfg.stn - 1)) * 1000000UL / 16;
  prefs.begin("totals", false);  // rain totals, peak wind and the 24-hour chart
  wx.totalTips = prefs.getUInt("tot", 0);
  wx.dayStartTips = prefs.getUInt("dayS", wx.totalTips);
  wx.yearStartTips = prefs.getUInt("yrS", 0);
  wx.yearReset = prefs.getBool("yrR", false);
  wx.hourAgoTips = wx.totalTips;
  wx.peakToday = prefs.getUChar("pk", 0);
  lastRainCount = prefs.getInt("rc", -1);
  loadHist();

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);
  int st = radio.beginFSK(FREQ_US[0], 19.2, 9.9, 50.0, 10, 32, false);
  uint8_t sync[] = {0xCB, 0x89};
  if (st == RADIOLIB_ERR_NONE) st = radio.setSyncWord(sync, 2);
  if (st == RADIOLIB_ERR_NONE) st = radio.setCRC(false);
  if (st == RADIOLIB_ERR_NONE) st = radio.fixedPacketLengthMode(10);
  if (st == RADIOLIB_ERR_NONE) st = radio.setDataShaping(RADIOLIB_SHAPING_0_5);
  if (st == RADIOLIB_ERR_NONE) st = radio.setEncoding(RADIOLIB_ENCODING_NRZ);
  Serial.printf("\nDavis weather receiver " FW_VERSION ". Radio setup: %d. Station %d. Indoor sensor: %s\n",
                st, cfg.stn, bmeOk ? "found" : "not found");
  radio.setPacketReceivedAction(onPacket);
  searchSince = millis();
  tune(0);
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0);  // network on core 0
}

void loop() {
  static uint32_t rLast = 0, lastShown = 0;
  if (gotPacket) { gotPacket = false; handlePacket(); }

  if (locked && (int32_t)(micros() - lastRx) > (int32_t)(INTERVAL_US + LATE_US)) {
    lastRx += INTERVAL_US;
    missed++;
    noteSignal(false);
    if (++missRow >= RESYNC_AFTER) {
      locked = false;
      searchSince = millis();
      Serial.println("Lost the station, searching again");
    }
    tune(chan + 1);
  }

  if (!locked && millis() - searchSince > SEARCH_DWELL_MS) {
    searchSince = millis();
    tune(chan + 1);
  }

  if (micros() - rLast > 1000) {  // sample the signal level without restarting the receiver
    rLast = micros();
    float r = radio.getRSSI(false, true);
    if (r > peakRssi) peakRssi = r;
  }

  housekeeping();

  if (millis() - lastShown > 500) {
    lastShown = millis();
    digitalWrite(LED_PIN, LOW);
    show();
  }
}
