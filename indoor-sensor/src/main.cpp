// Backyard Weather indoor sensor
// Adafruit QT Py ESP32-S2 with a BME280 plugged into its STEMMA QT socket.
// Joins your home Wi-Fi, finds the Backyard Weather receiver on the network by itself,
// and sends indoor temperature, humidity and air pressure about once a minute.
//
// First start (or Wi-Fi not found for 2 minutes): it opens a Wi-Fi network called
// "Indoor-Sensor-Setup". Join it from a phone and enter your Wi-Fi name and password.
//
// Status light: short green blink = reading sent, red = could not reach the receiver,
// purple = sensor not found, blue = waiting in setup mode.
//
// License: GPL-3.0 (see LICENSE in the main project).

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Adafruit_BME280.h>
#include <Adafruit_NeoPixel.h>

#if __has_include("secrets.h")
#include "secrets.h"  // optional, private: your own Wi-Fi as the default
#endif
#ifndef WIFI_NAME
#define WIFI_NAME ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

static const char *SETUP_AP = "Indoor-Sensor-Setup";
static const uint32_t SEND_EVERY_MS = 60000;

Adafruit_BME280 bme;
Adafruit_NeoPixel pixel(1, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);
Preferences prefs;
WebServer server(80);
DNSServer dns;
String ssid, pass;
bool bmeOk = false, apOn = false;
IPAddress rxIp;
uint32_t lastSend = 0;
int fails = 0;

bool configured(const String &s) { return s.length() && s.indexOf("type your") < 0; }

void blink(uint8_t r, uint8_t g, uint8_t b, int ms = 80) {
  pixel.setPixelColor(0, pixel.Color(r, g, b)); pixel.show();
  delay(ms);
  pixel.setPixelColor(0, 0); pixel.show();
}

bool findSensor() {
  Wire1.begin(SDA1, SCL1);  // the STEMMA QT socket on the QT Py ESP32-S2
  if (bme.begin(0x77, &Wire1) || bme.begin(0x76, &Wire1)) return true;
  Wire.begin();
  return bme.begin(0x77, &Wire) || bme.begin(0x76, &Wire);
}

// ---------- setup hotspot ----------
String esc(const String &s) { String o = s; o.replace("&", "&amp;"); o.replace("\"", "&quot;"); o.replace("<", "&lt;"); return o; }

void handleSetup() {
  String h = F("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
               "<title>Indoor sensor setup</title><style>body{font:18px system-ui,sans-serif;margin:0;background:#101820;color:#eef}"
               "main{max-width:480px;margin:auto;padding:20px}label{display:block;margin:18px 0 6px;font-weight:600}"
               "input{width:100%;box-sizing:border-box;font-size:18px;padding:12px;border-radius:8px;border:1px solid #567}"
               "button{margin-top:24px;width:100%;font-size:20px;padding:14px;border:0;border-radius:8px;background:#ffc65c;font-weight:700}"
               "p{color:#bcd}</style></head><body><main><h1>Indoor sensor setup</h1>"
               "<p>Enter your home Wi-Fi. The sensor then finds your weather receiver by itself.</p>"
               "<form method=\"post\" action=\"/save\"><label>Wi-Fi name</label><input name=\"ssid\" autocapitalize=\"none\" value=\"");
  h += esc(ssid);
  h += F("\"><label>Wi-Fi password</label><input name=\"pass\" type=\"password\" placeholder=\"leave blank to keep the saved one\">"
         "<button>Save and restart</button></form></main></body></html>");
  server.send(200, "text/html", h);
}

void handleSave() {
  prefs.putString("ssid", server.arg("ssid"));
  if (server.arg("pass").length()) prefs.putString("pass", server.arg("pass"));
  server.send(200, "text/html", "<meta name=viewport content='width=device-width'><p style='font:20px sans-serif'>Saved. The sensor is restarting and joining your Wi-Fi. You can close this page.</p>");
  delay(1500);
  ESP.restart();
}

void startAP() {
  if (apOn) return;
  WiFi.disconnect();
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SETUP_AP);
  dns.start(53, "*", WiFi.softAPIP());
  server.on("/", handleSetup);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound([]() { server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/"); server.send(302); });
  server.begin();
  apOn = true;
  Serial.printf("Setup hotspot on: join \"%s\" from a phone\n", SETUP_AP);
}

// ---------- finding the receiver and sending ----------
bool findReceiver() {
  int n = MDNS.queryService("weatherrx", "tcp");
  if (n <= 0) return false;
  rxIp = MDNS.IP(0);
  Serial.printf("Receiver found: %s (%s)\n", MDNS.hostname(0).c_str(), rxIp.toString().c_str());
  return true;
}

bool sendReading() {
  if (!bmeOk) { blink(40, 0, 40); return false; }
  if (!bme.takeForcedMeasurement()) return false;
  float c = bme.readTemperature(), h = bme.readHumidity(), pa = bme.readPressure();
  Serial.printf("Indoor %.1f F, %.0f%%, %.0f Pa\n", c * 1.8 + 32, h, pa);
  if (rxIp == IPAddress() && !findReceiver()) { Serial.println("Receiver not found on the network yet"); return false; }
  HTTPClient http;
  http.setTimeout(5000);
  String url = "http://" + rxIp.toString() + "/indoor?t=" + String(c, 2) + "&h=" + String(h, 1) + "&pa=" + String(pa, 0);
  http.begin(url);
  int code = http.GET();
  http.end();
  if (code == 204) return true;
  Serial.printf("Receiver answered %d\n", code);
  rxIp = IPAddress();  // look it up again next time
  return false;
}

void setup() {
  Serial.begin(115200);
#if defined(NEOPIXEL_POWER)
  pinMode(NEOPIXEL_POWER, OUTPUT); digitalWrite(NEOPIXEL_POWER, HIGH);
#endif
  pixel.begin(); pixel.setBrightness(20);
  delay(1500);
  bmeOk = findSensor();
  if (bmeOk) bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1,
                             Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::FILTER_OFF);
  Serial.printf("Indoor sensor starting. BME280 %s\n", bmeOk ? "found" : "NOT found: check the cable");

  prefs.begin("indoor", false);
  ssid = prefs.getString("ssid", WIFI_NAME);
  pass = prefs.getString("pass", WIFI_PASSWORD);
  if (!configured(ssid)) { startAP(); return; }
  WiFi.setHostname("weather-indoor");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 120000) { blink(0, 0, 40, 40); delay(500); }
  if (WiFi.status() != WL_CONNECTED) { Serial.println("Wi-Fi not found"); startAP(); return; }
  Serial.printf("Wi-Fi connected: %s\n", WiFi.localIP().toString().c_str());
  MDNS.begin("weather-indoor");
  lastSend = millis() - SEND_EVERY_MS + 3000;  // first reading in 3 seconds
}

void loop() {
  if (apOn) {
    dns.processNextRequest(); server.handleClient();
    static uint32_t lb = 0; if (millis() - lb > 3000) { lb = millis(); blink(0, 0, 60, 300); }
    delay(5);
    return;
  }
  if (millis() - lastSend >= SEND_EVERY_MS) {
    lastSend = millis();
    if (WiFi.status() == WL_CONNECTED && sendReading()) { fails = 0; blink(0, 40, 0); }
    else { fails++; blink(50, 0, 0); }
    if (fails >= 30) ESP.restart();  // half an hour without success: start fresh
  }
  delay(50);
}
