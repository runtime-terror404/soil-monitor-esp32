#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include "config.h"
#include "sensors/NPKSensor.h"
#include "sensors/MoistureSensor.h"
#include "sensors/DHT11Sensor.h"
#include "display/DisplayManager.h"
#include "webpage.h"
#include "coefficients.h"

// --- Hardware Instances ---
NPKSensor        npkSensor(MAX485_RE, MAX485_DE, RS485_RX, RS485_TX);
MoistureSensor   moistureSensor(MOISTURE_PIN);
DHT11Sensor      dht11Sensor(DHT11_PIN);
DisplayManager   display(SCREEN_WIDTH, SCREEN_HEIGHT, OLED_ADDR);

// --- Web Server ---
AsyncWebServer server(80);

// --- Sensor Data Globals ---
uint16_t gN = 0, gP = 0, gK = 0;
int      gMoistureRaw = 0, gMoisturePct = 0;
float    gDhtTemp = NAN, gDhtHum = NAN;
uint8_t  gNpkError = 0;
bool     gNpkValid = false;  // true only after at least one successful read

// --- Calibration Deferred POST (avoids watchdog in async_tcp context) ---
volatile bool gCalibPending = false;
String gCalibName = "";

// --- V3 Calibration: Hardcoded Lab Reference Data (mg/kg) ---
// Lab values originally in kg/ha, converted: mg/kg = kg/ha / 2.24
// P is reported as P2O5, K as K2O (oxide forms matching sensor conversion)
struct LabRef {
  const char* name;
  float N;
  float P2O5;
  float K2O;
};

const LabRef gLabData[] = {
  {"T1",  82.9, 21.3, 110.4},
  {"T2",  75.2, 19.2,  85.0},
  {"T3",  52.9, 15.8, 102.9},
  {"T4",  53.8, 17.6,  95.8},
  {"T5", 127.8, 42.0, 156.7},
  {"T6",  78.0, 28.0, 114.2},
  {"T7",  68.0, 22.5, 164.9},
  {"T8",  92.6, 35.0, 143.0},
  {"T9",  77.1, 25.4, 128.8},
  {"T10",112.0, 30.9, 163.1},
  {"T11", 41.9, 11.7, 104.1},
  {"T12", 66.6, 12.8, 114.7},
  {"T13", 95.0, 33.4, 111.0},
  {"T14", 86.2, 23.4, 122.9},
  {"T15",137.7, 42.9, 161.5},
  {"T16", 97.0, 21.7, 119.8},
  {"T17",114.3, 28.4, 114.2},
  {"T18", 87.3, 32.2,  84.6},
  {"T19",118.2, 30.4, 139.6},
  {"T20", 86.6, 30.1, 140.5},
  {"T21", 70.0, 28.2,  99.9},
};
const int gLabDataCount = sizeof(gLabData) / sizeof(gLabData[0]);

// Current selected lab reference (set via API)
int gSelectedLabIndex = -1;  // -1 = none selected

// --- Timers ---
unsigned long prevNpkRead      = 0;
unsigned long prevMoistureRead = 0;
unsigned long prevDht11Read    = 0;
unsigned long prevScreenSwap   = 0;
unsigned long prevDisplayRefresh = 0;
unsigned long prevLog          = 0;
unsigned long prevWifiCheck    = 0;

// --- Screen State ---
int  currentScreen = 0;
const unsigned long screenDurations[] = {
  SCREEN_DURATION_IP,
  SCREEN_DURATION_NPK,
  SCREEN_DURATION_MOISTURE,
  SCREEN_DURATION_DHT11
};
const int screenCount = 4;

// --- WiFi Reconnect ---
unsigned long wifiDisconnectTime = 0;
bool wifiWasConnected = false;

// =============================================
// Helper: POST JSON to Google Script
// =============================================
bool postToGoogle(const String& url, JsonDocument& doc) {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  String body;
  serializeJson(doc, body);

  int code = http.POST(body);
  String response = http.getString();
  http.end();

  Serial.printf("Google POST code=%d  response=%s\n", code, response.c_str());

  if (code == HTTP_CODE_OK) {
    return true;
  }
  return false;
}

// =============================================
// Helper: Get current timestamp string
// =============================================
String getTimestamp() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "1970-01-01 00:00:00";
  }
  char buf[20];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(buf);
}

// =============================================
// SETUP
// =============================================
void setup() {
  Serial.begin(115200);
  Wire.begin();

  // --- Init Display ---
  if (!display.begin()) {
    Serial.println("SSD1306 allocation failed");
    for (;;);
  }
  delay(1500);

  // --- Connect WiFi ---
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  wifiWasConnected = true;

  // Config time via NTP (needed for calibration timestamps)
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");

  // --- Web Server Routes ---

  // Route: Main dashboard
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(200, "text/html", index_html);
  });

  // Route: Live JSON data API
  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["n"] = gN;
    doc["p"] = gP;
    doc["k"] = gK;
    doc["npkError"] = gNpkError;
    doc["moisture"] = gMoisturePct;
    doc["moistureRaw"] = gMoistureRaw;
    doc["dhtTemp"] = gDhtTemp;
    doc["dhtHum"] = gDhtHum;
    doc["uptime"] = millis() / 1000;

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
  });

  // Route: History proxy (ESP32 fetches from Google, browser avoids CORS)
  server.on("/api/history", HTTP_GET, [](AsyncWebServerRequest* request) {
    static String cachedHistory = "{}";
    static unsigned long lastFetch = 0;
    unsigned long now = millis();

    // Cache for 60s to avoid hammering Google on browser refresh
    if (now - lastFetch < 60000) {
      request->send(200, "application/json", cachedHistory);
      return;
    }

    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      http.begin(LOG_SCRIPT_URL);
      int code = http.GET();
      if (code == HTTP_CODE_OK) {
        cachedHistory = http.getString();
        lastFetch = now;
      } else {
        Serial.printf("History fetch failed: %d\n", code);
      }
      http.end();
    }
    request->send(200, "application/json", cachedHistory);
  });

  // Route: Calibration — deferred to loop() to avoid watchdog in async_tcp
  server.on("/api/calibrate", HTTP_POST,
    [](AsyncWebServerRequest* request) {
      // Body handler below does the work
    },
    nullptr,  // no upload handler
    [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {

    // Only process when all chunks received
    if (index + len < total) return;

    JsonDocument inDoc;
    DeserializationError err = deserializeJson(inDoc, data, len);
    if (err) {
      request->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Invalid JSON\"}");
      return;
    }

    const char* name = inDoc["name"];
    if (!name || strlen(name) == 0) {
      request->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Sample name required\"}");
      return;
    }

    // Defer blocking Google POST to main loop
    gCalibName = String(name);
    gCalibPending = true;

    Serial.printf("Calibration: sample '%s' queued -> N=%d P=%d K=%d M=%d%%\n",
                  name, gN, gP, gK, gMoisturePct);

    request->send(200, "application/json", "{\"status\":\"ok\",\"msg\":\"Saved to calibration sheet\"}");
  });

  // Route: V3 Model Test — set sample + return predictions/errors
  server.on("/api/v3/test", HTTP_POST,
    [](AsyncWebServerRequest* request) {},
    nullptr,
    [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
      if (index + len < total) return;

      JsonDocument inDoc;
      DeserializationError err = deserializeJson(inDoc, data, len);
      if (err) {
        request->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Invalid JSON\"}");
        return;
      }

      const char* name = inDoc["name"];
      if (!name || strlen(name) == 0) {
        gSelectedLabIndex = -1;
        request->send(200, "application/json", "{\"status\":\"ok\",\"msg\":\"Cleared\"}");
        return;
      }

      for (int i = 0; i < gLabDataCount; i++) {
        if (strcmp(gLabData[i].name, name) == 0) {
          gSelectedLabIndex = i;
          request->send(200, "application/json", "{\"status\":\"ok\",\"msg\":\"Sample set\"}");
          return;
        }
      }
      gSelectedLabIndex = -1;
      request->send(404, "application/json", "{\"status\":\"error\",\"msg\":\"Sample not found in lab data\"}");
    });

  // Route: V3 Model Predictions — 3 models (raw only) + optional errors
  server.on("/api/v3/predictions", HTTP_GET, [](AsyncWebServerRequest* request) {
    DynamicJsonDocument doc(4096);

    float sn = (float)gN;
    float sp = (float)gP;
    float sk = (float)gK;
    float m  = (float)gMoisturePct;

    if (m < 1.0f) m = 1.0f;

    doc["sensor"]["n"] = sn;
    doc["sensor"]["p"] = sp;
    doc["sensor"]["k"] = sk;
    doc["sensor"]["moisture"] = m;
    doc["npkError"] = gNpkError;
    doc["selected"] = (gSelectedLabIndex >= 0) ? gLabData[gSelectedLabIndex].name : nullptr;

    if (gNpkError == 0) {
      // Model 1 - Simple Linear
      doc["m1"]["n"] = model1r_N(sn);
      doc["m1"]["p"] = model1r_P(sp);
      doc["m1"]["k"] = model1r_K(sk);

      // Model 2 - Linear + Moisture
      doc["m2"]["n"] = model2r_N(sn, m);
      doc["m2"]["p"] = model2r_P(sp, m);
      doc["m2"]["k"] = model2r_K(sk, m);

      // Model 4 - Power Law
      doc["m4"]["n"] = model4r_N(sn);
      doc["m4"]["p"] = model4r_P(sp);
      doc["m4"]["k"] = model4r_K(sk);
    }

    if (gSelectedLabIndex >= 0) {
      float labN = gLabData[gSelectedLabIndex].N;
      float labP = gLabData[gSelectedLabIndex].P2O5;
      float labK = gLabData[gSelectedLabIndex].K2O;

      doc["lab"]["n"] = labN;
      doc["lab"]["p"] = labP;
      doc["lab"]["k"] = labK;

      if (gNpkError == 0) {
        doc["err"]["m1"]["n"] = ((model1r_N(sn) - labN) / labN) * 100.0f;
        doc["err"]["m1"]["p"] = ((model1r_P(sp) - labP) / labP) * 100.0f;
        doc["err"]["m1"]["k"] = ((model1r_K(sk) - labK) / labK) * 100.0f;

        doc["err"]["m2"]["n"] = ((model2r_N(sn,m) - labN) / labN) * 100.0f;
        doc["err"]["m2"]["p"] = ((model2r_P(sp,m) - labP) / labP) * 100.0f;
        doc["err"]["m2"]["k"] = ((model2r_K(sk,m) - labK) / labK) * 100.0f;

        doc["err"]["m4"]["n"] = ((model4r_N(sn) - labN) / labN) * 100.0f;
        doc["err"]["m4"]["p"] = ((model4r_P(sp) - labP) / labP) * 100.0f;
        doc["err"]["m4"]["k"] = ((model4r_K(sk) - labK) / labK) * 100.0f;
      }
    }

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
  });

  // Route: V3 Save — POST error data to Google Sheets
  server.on("/api/v3/save", HTTP_POST,
    [](AsyncWebServerRequest* request) {},
    nullptr,
    [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
      if (index + len < total) return;

      if (gSelectedLabIndex < 0 || gNpkError != 0) {
        request->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"No sample selected or sensor error\"}");
        return;
      }

      JsonDocument inDoc;
      DeserializationError err = deserializeJson(inDoc, data, len);
      if (err) {
        request->send(400, "application/json", "{\"status\":\"error\",\"msg\":\"Invalid JSON\"}");
        return;
      }

      float sn = (float)gN;
      float sp = (float)gP;
      float sk = (float)gK;
      float m  = (float)gMoisturePct;
      if (m < 1.0f) m = 1.0f;

      float labN = gLabData[gSelectedLabIndex].N;
      float labP = gLabData[gSelectedLabIndex].P2O5;
      float labK = gLabData[gSelectedLabIndex].K2O;

      float m1n = model1r_N(sn), m1p = model1r_P(sp), m1k = model1r_K(sk);
      float m2n = model2r_N(sn,m), m2p = model2r_P(sp,m), m2k = model2r_K(sk,m);
      float m4n = model4r_N(sn), m4p = model4r_P(sp), m4k = model4r_K(sk);

      JsonDocument outDoc;
      outDoc["timestamp"] = getTimestamp();
      outDoc["sample_name"] = gLabData[gSelectedLabIndex].name;

      // N
      outDoc["lab_n"] = labN;
      outDoc["raw_n"] = sn;
      outDoc["linear_n"] = m1n;
      outDoc["linear_n_err"] = ((m1n - labN) / labN) * 100.0f;
      outDoc["moistlin_n"] = m2n;
      outDoc["moistlin_n_err"] = ((m2n - labN) / labN) * 100.0f;
      outDoc["power_n"] = m4n;
      outDoc["power_n_err"] = ((m4n - labN) / labN) * 100.0f;

      // P
      outDoc["lab_p"] = labP;
      outDoc["raw_p"] = sp;
      outDoc["linear_p"] = m1p;
      outDoc["linear_p_err"] = ((m1p - labP) / labP) * 100.0f;
      outDoc["moistlin_p"] = m2p;
      outDoc["moistlin_p_err"] = ((m2p - labP) / labP) * 100.0f;
      outDoc["power_p"] = m4p;
      outDoc["power_p_err"] = ((m4p - labP) / labP) * 100.0f;

      // K
      outDoc["lab_k"] = labK;
      outDoc["raw_k"] = sk;
      outDoc["linear_k"] = m1k;
      outDoc["linear_k_err"] = ((m1k - labK) / labK) * 100.0f;
      outDoc["moistlin_k"] = m2k;
      outDoc["moistlin_k_err"] = ((m2k - labK) / labK) * 100.0f;
      outDoc["power_k"] = m4k;
      outDoc["power_k_err"] = ((m4k - labK) / labK) * 100.0f;

      if (WiFi.status() == WL_CONNECTED) {
        HTTPClient http;
        http.begin(ERR_LOG_SCRIPT_URL);
        http.addHeader("Content-Type", "application/json");
        String body;
        serializeJson(outDoc, body);
        int code = http.POST(body);
        http.end();
        if (code == HTTP_CODE_OK) {
          request->send(200, "application/json", "{\"status\":\"ok\",\"msg\":\"Saved\"}");
        } else {
          request->send(500, "application/json", "{\"status\":\"error\",\"msg\":\"Sheet POST failed\"}");
        }
      } else {
        request->send(503, "application/json", "{\"status\":\"error\",\"msg\":\"WiFi down\"}");
      }
    });

  server.begin();
  Serial.println("HTTP server started");

  // --- Init Sensors ---
  npkSensor.begin(NPK_SLAVE_ID, NPK_BAUD_RATE);
  moistureSensor.begin(MOISTURE_AIR_VALUE, MOISTURE_WATER_VALUE);
  dht11Sensor.begin();

  Serial.println("Sensors initialized");
  Serial.println("Ready.");
}

// =============================================
// LOOP
// =============================================
void loop() {
  unsigned long now = millis();

  // --- Task 1: Read NPK (every 2s) ---
  if (now - prevNpkRead >= INTERVAL_NPK_READ) {
    prevNpkRead = now;
    if (npkSensor.read()) {
      uint16_t newN = npkSensor.getN();
      uint16_t newP = npkSensor.getP();
      uint16_t newK = npkSensor.getK();
      if (newN != gN || newP != gP || newK != gK || !gNpkValid) {
        Serial.printf("NPK: N=%d P=%d K=%d\n", newN, newP, newK);
      }
      gN = newN; gP = newP; gK = newK;
      gNpkError = 0;
      gNpkValid = true;
    } else {
      uint8_t err = npkSensor.getLastError();
      if (err != gNpkError) {
        Serial.printf("NPK Modbus error: 0x%02X (timeout, check RS485 wiring/power)\n", err);
      }
      gNpkError = err;
    }
  }

  // --- Task 2: Read Moisture (every 1s) with 10-sample rolling average ---
  if (now - prevMoistureRead >= INTERVAL_MOISTURE_READ) {
    prevMoistureRead = now;
    static int mbuf[10] = {0};
    static int midx = 0, mcnt = 0;

    moistureSensor.read();
    mbuf[midx] = moistureSensor.getRaw();
    midx = (midx + 1) % 10;
    if (mcnt < 10) mcnt++;

    long sum = 0;
    for (int i = 0; i < mcnt; i++) sum += mbuf[i];
    gMoistureRaw = sum / mcnt;
    gMoisturePct = constrain(map(gMoistureRaw, MOISTURE_AIR_VALUE, MOISTURE_WATER_VALUE, 0, 100), 0, 100);

    static unsigned long lastMoisturePrint = 0;
    if (now - lastMoisturePrint >= 10000) {
      lastMoisturePrint = now;
      Serial.printf("Moisture: raw=%d (smoothed)  pct=%d%%\n", gMoistureRaw, gMoisturePct);
    }
  }

  // --- Task 3: Read DHT11 (every 2s) ---
  if (now - prevDht11Read >= INTERVAL_DHT11_READ) {
    prevDht11Read = now;
    if (dht11Sensor.read()) {
      gDhtTemp = dht11Sensor.getTemperature();
      gDhtHum  = dht11Sensor.getHumidity();
    }
    // Currently always returns false — keeps NaN globals
  }

  // --- Task 4: Swap OLED Screen (variable duration) ---
  if (now - prevScreenSwap >= screenDurations[currentScreen]) {
    prevScreenSwap = now;
    currentScreen++;
    if (currentScreen >= screenCount) currentScreen = 0;
  }

  // --- Task 5: Refresh OLED (every 200ms) ---
  if (now - prevDisplayRefresh >= INTERVAL_DISPLAY_REFRESH) {
    prevDisplayRefresh = now;
    switch (currentScreen) {
      case 0: display.showIPScreen(WiFi.localIP().toString()); break;
      case 1: display.showNPKScreen(gN, gP, gK, gNpkValid);   break;
      case 2: display.showMoistureScreen(gMoisturePct);       break;
      case 3: display.showDHT11Screen(gDhtTemp, gDhtHum);     break;
    }
  }

  // --- Task 6: Google Sheets Auto-Logging (every 5 min) ---
  if (now - prevLog >= INTERVAL_LOG) {
    prevLog = now;
    if (WiFi.status() == WL_CONNECTED) {
      JsonDocument doc;
      doc["n"] = gN;
      doc["p"] = gP;
      doc["k"] = gK;
      doc["moisture"] = gMoisturePct;
      doc["dhtTemp"] = gDhtTemp;
      doc["dhtHum"] = gDhtHum;

      Serial.println("Auto-logging to Google Sheets...");
      postToGoogle(LOG_SCRIPT_URL, doc);
    } else {
      Serial.println("Auto-log skipped (WiFi down)");
    }
  }

  // --- Task 7: WiFi Reconnect (every 10s) ---
  if (now - prevWifiCheck >= INTERVAL_WIFI_CHECK) {
    prevWifiCheck = now;
    if (WiFi.status() != WL_CONNECTED) {
      if (wifiWasConnected) {
        wifiDisconnectTime = now;
        wifiWasConnected = false;
        Serial.println("WiFi disconnected! Attempting reconnect...");
      }
      WiFi.reconnect();
    } else if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.printf("WiFi reconnected! IP: %s\n", WiFi.localIP().toString().c_str());
    }
  }

  // --- Task 8: Deferred Calibration POST (runs in loop, not async_tcp) ---
  if (gCalibPending) {
    gCalibPending = false;

    JsonDocument outDoc;
    outDoc["name"] = gCalibName;
    outDoc["n"] = gN;
    outDoc["p"] = gP;
    outDoc["k"] = gK;
    outDoc["moisture"] = gMoisturePct;
    outDoc["timestamp"] = getTimestamp();

    Serial.printf("Calibration: POSTing sample '%s' -> N=%d P=%d K=%d M=%d%%\n",
                  gCalibName.c_str(), gN, gP, gK, gMoisturePct);

    postToGoogle(CALIBRATION_SCRIPT_URL, outDoc);
  }
}
