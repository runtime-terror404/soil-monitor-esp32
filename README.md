# Soil Monitor — ESP32 Sensor Node

WiFi-connected soil monitoring device built on an ESP32 DOIT DevKit V1: a Labart
LNPK-101 NPK sensor over RS485/Modbus, a Crowtail capacitive soil-moisture sensor,
a DHT11 temperature/humidity sensor, a 128×64 OLED status display, and a web
dashboard with Google Sheets logging and on-device V3 calibration models.

![Dashboard UI](docs/dashboard.png)

> [!NOTE]
> Every feature described here — including the V3 model-test section and the
> error-log save — was verified on hardware and demonstrated at our end-semester
> project exam.

## Features

- **NPK sensing** — Labart LNPK-101 on RS485/Modbus (slave 1, 9600 baud). Keeps
  the last good values on a Modbus error and exposes an OK/ERR flag on the dashboard.
- **Soil moisture** — 10-sample rolling average of the analog sensor on GPIO34,
  mapped to 0–100 % from air/water calibration points; raw ADC value displayed too.
- **Temperature & humidity** — DHT11 on GPIO12 (`--` shown until a valid read).
- **OLED status display** — 128×64 SSD1306 cycling IP / NPK / moisture / DHT11 screens.
- **Web dashboard** — live cards, NPK OK/ERR flags, 4-dataset trend chart
  (24-point sliding window ≈ 2 hours), calibration save, V3 model-test cards and
  a live clock in a 12-column responsive grid.
- **Google Sheets logging** — auto-log every 5 minutes, manual calibration readings
  and V3 error-log rows via three Google Apps Scripts.
- **V3 calibration models** — M1 Simple Linear, M2 Linear + Moisture and M4 Power
  Law evaluated on live sensor readings (raw-data fits; see
  [calibration/README.md](calibration/README.md)).

## Hardware

| Component | Details |
|---|---|
| MCU | ESP32 DOIT DevKit V1 (Arduino framework) |
| NPK sensor | Labart LNPK-101 via MAX485 RS485 transceiver |
| Soil moisture | Crowtail-Capacitive Moisture V2.0 (analog) |
| Temperature / humidity | DHT11 |
| Display | SSD1306 128×64 OLED, I²C address `0x3C` |
| Power | USB 5 V |

![System block diagram](docs/system-block-diagram.svg)

### Pin mapping

| ESP32 GPIO | Function | Connects to |
|---|---|---|
| 4 | MAX485 RE (active LOW) | MAX485 RE |
| 5 | MAX485 DE (active HIGH) | MAX485 DE |
| 16 | UART2 RX | MAX485 RO |
| 17 | UART2 TX | MAX485 DI |
| 34 | ADC1_CH6 | Moisture sensor |
| 12 | Digital | DHT11 data |
| 21 | I²C SDA | OLED SDA |
| 22 | I²C SCL | OLED SCL |

## Repository layout

```
.
├── src/                      firmware (PlatformIO project)
│   ├── main.cpp              setup, 8-task millis() loop, HTTP routes
│   ├── config.example.h      configuration template (copy to config.h)
│   ├── webpage.h             dashboard HTML/CSS/JS served from PROGMEM
│   ├── coefficients.h        generated V3 calibration functions
│   ├── sensors/              NPKSensor, MoistureSensor, DHT11Sensor
│   └── display/              DisplayManager (SSD1306 screens)
├── appscript/                Google Apps Script backends + setup README
├── calibration/              V3 calibration data, fitting scripts, results
├── docs/                     dashboard screenshot, system block diagram (SVG)
├── platformio.ini            board, framework and library dependencies
└── LICENSE
```

## Getting started

### 1. Configure

```bash
cp src/config.example.h src/config.h
```

Then edit `src/config.h`:

- `WIFI_SSID`, `WIFI_PASSWORD`
- `LOG_SCRIPT_URL`, `CALIBRATION_SCRIPT_URL`, `ERR_LOG_SCRIPT_URL` — Google Apps
  Script Web App URLs (see below)

Also update the two browser-side constants in `src/webpage.h`:

- `LOG_SCRIPT_URL` — must match `config.h` (the dashboard fetches chart history
  directly from Google)
- `CALIB_SHEET_URL` — share link of the calibration sheet for the "View Sheet" button

`src/config.h` is gitignored so your credentials and URLs stay out of the repo.

### 2. Set up the Google Sheets backends

Create three Google Sheets (Auto-Log, Calibration, V3 Error Log), paste the
matching Apps Script from [`appscript/`](appscript/README.md) into each via
**Extensions → Apps Script**, deploy it as a Web App (**Execute as: Me**,
**Who has access: Anyone**) and copy the `/exec` URL into `config.h`.
Step-by-step instructions, required row-1 headers and payload formats are in
[appscript/README.md](appscript/README.md).

### 3. Build and flash

```bash
pio run               # build
pio run -t upload     # flash the ESP32
pio device monitor    # serial monitor (115200 baud)
```

PlatformIO installs the libraries listed in `platformio.ini` automatically:
ModbusMaster `^2.0.1`, Adafruit GFX `^1.11.9`, Adafruit SSD1306 `^2.5.9`,
ArduinoJson `^7.0.4`, ESPAsyncWebServer `^3.1.5`, DHT sensor library `^1.4.6`,
Adafruit Unified Sensor `^1.1.14`.

## Configuration reference

Pins are listed in [Pin mapping](#pin-mapping); the remaining settings live in
`src/config.h`.

| Setting | Default | Description |
|---|---|---|
| `NPK_SLAVE_ID` | 1 | Modbus slave address of the NPK sensor |
| `NPK_BAUD_RATE` | 9600 | RS485 baud rate |
| `NPK_REG_N/P/K` | `0x0000`–`0x0002` | Holding registers read for N, P, K (mg/kg) |
| `MOISTURE_AIR_VALUE` | 3600 | Raw ADC reading, sensor in open air (0 %) |
| `MOISTURE_WATER_VALUE` | 1900 | Raw ADC reading, sensor in water (100 %) |
| `INTERVAL_NPK_READ` | 2000 ms | NPK polling interval |
| `INTERVAL_MOISTURE_READ` | 1000 ms | Moisture sampling interval |
| `INTERVAL_DHT11_READ` | 2000 ms | DHT11 polling interval |
| `INTERVAL_DISPLAY_REFRESH` | 200 ms | OLED redraw interval |
| `INTERVAL_LOG` | 300000 ms | Google Sheets auto-log interval (5 min) |
| `INTERVAL_WIFI_CHECK` | 10000 ms | WiFi reconnect check interval |
| `SCREEN_DURATION_*` | 5000 / 10000 ms | OLED screen dwell times (IP 5 s, others 10 s) |

To recalibrate moisture, note the `raw=` value printed on the serial monitor
with the sensor in open air and submerged in water, then update
`MOISTURE_AIR_VALUE` and `MOISTURE_WATER_VALUE`.

## Web dashboard and API

### HTTP routes

| Route | Method | Purpose |
|---|---|---|
| `/` | GET | Dashboard HTML (served from PROGMEM) |
| `/api/data` | GET | Live JSON: `n`, `p`, `k`, `npkError`, `moisture`, `moistureRaw`, `dhtTemp`, `dhtHum`, `uptime` |
| `/api/history` | GET | Cached (60 s) GET proxy of the auto-log sheet |
| `/api/calibrate` | POST | `{"name": "..."}` queues a deferred POST to the calibration sheet |
| `/api/v3/test` | POST | `{"name": "T5"}` selects a lab reference sample; blank clears; 404 if unknown |
| `/api/v3/predictions` | GET | M1/M2/M4 predictions for the current readings; lab values and error % when a sample is selected |
| `/api/v3/save` | POST | Posts the 26-column V3 comparison row to the error-log sheet |

Dashboard behaviour: live cards update every 5 s; the chart fetches the auto-log
sheet in the browser and keeps the last 24 points (~2 h), with gaps bridged;
V3 predictions refresh every 5 s while a sample is selected. Error percentages
are shown green below 10 % and red otherwise.

### OLED screen cycle

| Screen | Content | Duration |
|---|---|---|
| 0 | Header + WiFi IP address | 5 s |
| 1 | NPK values (mg/kg); shows `NO SENSOR` until the first good read | 10 s |
| 2 | Soil moisture % + fill bar | 10 s |
| 3 | DHT11 temperature and humidity (`--` for NaN) | 10 s |

## Firmware architecture

Modular classes — `NPKSensor`, `MoistureSensor`, `DHT11Sensor`, `DisplayManager` —
driven by a non-blocking `millis()` loop in `src/main.cpp` with 8 tasks:

| # | Task | Interval | Notes |
|---|---|---|---|
| 1 | Read NPK | 2000 ms | Keeps last good values on Modbus error; exposes error code |
| 2 | Read moisture | 1000 ms | 10-sample rolling average, mapped to 0–100 % |
| 3 | Read DHT11 | 2000 ms | Keeps last valid values on NaN |
| 4 | Swap OLED screen | 5/10/10/10 s | Cycles the 4 display screens |
| 5 | Refresh OLED | 200 ms | Redraws the active screen |
| 6 | Google Sheets auto-log | 300000 ms | POSTs sensor snapshot to the auto-log sheet |
| 7 | WiFi reconnect | 10000 ms | Reconnects if the connection drops |
| 8 | Deferred calibration POST | on demand | Runs in the loop to avoid blocking the async TCP task |

The V3 save POST runs inside its route handler.

## Calibration (V3)

The dashboard's V3 Model Test section evaluates three regression models fitted
to 61 raw sensor readings from 10 soil samples against laboratory reference data
(hardcoded for samples `T1`–`T21`): Lab values were converted from kg/ha
(÷ 2.24); P is compared as P₂O₅ and K as K₂O.

| Model | Form |
|---|---|
| M1 Simple Linear | `Lab = a·S + b` |
| M2 Linear + Moisture | `Lab = a·S + b·M + c` |
| M4 Power Law | `Lab = a·S^b` |

`S` is the sensor reading (mg/kg) and `M` the moisture percentage. Only the
raw-data fits are used in firmware.

> [!WARNING]
> The V3 models cannot reliably recover lab values: on unseen samples the simple
> linear model averaged 14.6 % (N), 18.6 % (P) and 12.7 % (K) absolute error, and
> predictions cluster near the dataset average.
> The limitation is physical, not mathematical — the ISE sensor measures
> dissolved, plant-available ions, while the lab reference is a total-nutrient
> digest, so the two are not the same quantity.
> Treat model output as a rough indicator, not a lab-grade measurement. Details,
> limitations, future-work steps and reproduction instructions are in
> [calibration/README.md](calibration/README.md).

## Authors

- [Dibyendu Maity](https://github.com/runtime-terror404)
- [Avijit Sarkar](mailto:sarkaravijit838@gmail.com)
- [Swati Kumari](mailto:swatigupta81021@gmail.com)

---

MIT licensed — see [LICENSE](LICENSE).
