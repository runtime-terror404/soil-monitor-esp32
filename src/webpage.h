#ifndef WEBPAGE_H
#define WEBPAGE_H

#include <Arduino.h>

const char index_html[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>Soil Monitor</title>
  <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
  <link href="https://fonts.googleapis.com/css2?family=Inter:wght@200;400;600&display=swap" rel="stylesheet" />
  <link href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.4.0/css/all.min.css" rel="stylesheet" />

  <style>
    :root {
      --bg-base: #0a0a0c;
      --bg-card: #141418;
      --border-color: #222228;
      --text-main: #ffffff;
      --text-muted: #888891;
      --accent-n: #ff8a65;
      --accent-p: #81c784;
      --accent-k: #4fc3f7;
      --accent-moist: #4fc3f7;
      --accent-temp: #ff8a65;
      --accent-hum: #81c784;
      --accent-calib: #ffd54f;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0; padding: 1.5rem;
      font-family: "Inter", sans-serif;
      background-color: var(--bg-base);
      color: var(--text-main);
      min-height: 100vh;
    }
    .dashboard-container {
      max-width: 1400px; margin: 0 auto;
      display: grid; grid-template-columns: repeat(12, 1fr); gap: 1.2rem;
    }
    .header {
      grid-column: 1 / -1; display: flex; justify-content: space-between;
      align-items: flex-end; padding-bottom: 1rem;
      border-bottom: 1px solid var(--border-color); margin-bottom: 0.5rem;
    }
    .header-left h1 { margin: 0; font-size: 1.4rem; font-weight: 600; letter-spacing: 1px; }
    .header-left p { margin: 4px 0 0 0; color: var(--text-muted); font-size: 0.85rem; }
    .header-right { text-align: right; }
    .header-right #time { font-size: 1.8rem; font-weight: 200; margin: 0; }
    .header-right #date { color: var(--text-muted); font-size: 0.85rem; margin: 0; }

    .card {
      background-color: var(--bg-card); border: 1px solid var(--border-color);
      border-radius: 14px; padding: 1.2rem; display: flex;
      flex-direction: column; justify-content: space-between;
    }
    .sensor-card { grid-column: span 4; height: 140px; }
    .npk-card { grid-column: span 4; height: 130px; }
    .calib-card { grid-column: span 12; height: auto; }
    .chart-card { grid-column: 1 / -1; height: 380px; padding: 1.5rem; }

    .card-header { display: flex; justify-content: space-between; align-items: center; color: var(--text-muted); font-size: 0.8rem; text-transform: uppercase; letter-spacing: 1px; }
    .card-value { font-size: 2.4rem; font-weight: 200; margin: 0; line-height: 1; }
    .npk-card .card-value { font-size: 2rem; }
    .unit { font-size: 0.85rem; color: var(--text-muted); font-weight: 400; }
    .card-footer { font-size: 0.75rem; color: var(--text-muted); }
    .footer-row { display: flex; justify-content: space-between; }
    .npk-err-ok { color: #81c784; }
    .npk-err-bad { color: #ef5350; }

    .ic-n { color: var(--accent-n); }
    .ic-p { color: var(--accent-p); }
    .ic-k { color: var(--accent-k); }
    .ic-moist { color: var(--accent-moist); }
    .ic-temp { color: var(--accent-temp); }
    .ic-hum { color: var(--accent-hum); }

    .calib-row { display: flex; align-items: center; gap: 12px; flex-wrap: wrap; }
    .calib-row input {
      background: var(--bg-base); color: var(--text-main);
      border: 1px solid var(--border-color); border-radius: 8px;
      padding: 10px 16px; font-size: 1rem; font-family: "Inter", sans-serif;
      flex: 1; min-width: 200px; outline: none;
    }
    .calib-row input:focus { border-color: var(--accent-calib); }
    .calib-row button {
      background: var(--accent-calib); color: var(--bg-base);
      border: none; border-radius: 8px; padding: 10px 24px;
      font-size: 1rem; font-weight: 600; font-family: "Inter", sans-serif;
      cursor: pointer; transition: opacity 0.2s;
    }
    .calib-row button:hover { opacity: 0.85; }
    #calibMsg { font-size: 0.85rem; margin-top: 8px; min-height: 20px; }
    .calib-ok { color: #81c784; }
    .calib-err { color: #ef5350; }

    @media (max-width: 1024px) { .sensor-card { grid-column: span 6; } .npk-card { grid-column: span 6; } }
    @media (max-width: 768px) { .sensor-card, .npk-card { grid-column: span 12; } }

    .v3-section { grid-column: 1 / -1; display: grid; grid-template-columns: repeat(12,1fr); gap: 1rem; }
    .v3-controls { grid-column: 1 / -1; display: flex; align-items: center; gap: 12px; flex-wrap: wrap; padding: 1rem; background: var(--bg-card); border: 1px solid var(--border-color); border-radius: 14px; }
    .v3-controls input { background: var(--bg-base); color: var(--text-main); border: 1px solid var(--border-color); border-radius: 8px; padding: 10px 16px; font-size: 1rem; font-family: "Inter", sans-serif; flex: 1; min-width: 150px; outline: none; }
    .v3-controls input:focus { border-color: var(--accent-calib); }
    .v3-controls button { border: none; border-radius: 8px; padding: 10px 24px; font-size: 0.9rem; font-weight: 600; font-family: "Inter", sans-serif; cursor: pointer; }
    .btn-set { background: #4caf50; color: #fff; }
    .btn-save { background: var(--accent-calib); color: var(--bg-base); }
    .v3-model-card { grid-column: span 4; background: var(--bg-card); border: 1px solid var(--border-color); border-radius: 14px; padding: 1rem; }
    .v3-model-card h3 { margin: 0 0 8px 0; font-size: 0.95rem; font-weight: 600; color: var(--accent-calib); }
    .v3-row { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; font-size: 0.85rem; }
    .v3-label { color: var(--text-muted); }
    .v3-val { text-align: right; font-weight: 600; }
    .v3-err { text-align: right; font-weight: 600; }
    .v3-err-pos { color: #ef5350; }
    .v3-err-neg { color: #ef5350; }
    .v3-err-ok { color: #81c784; }
    .v3-model-card .version-label { font-size: 0.7rem; color: var(--text-muted); text-transform: uppercase; letter-spacing: 1px; margin-top: 8px; border-top: 1px solid var(--border-color); padding-top: 6px; }
  </style>
</head>
<body>
  <div class="dashboard-container">
    <div class="header">
      <div class="header-left">
        <h1>SOIL MONITOR</h1>
        <p><i class="fa-solid fa-microchip"></i> ESP32 NPK + Moisture Sensor Node</p>
      </div>
      <div class="header-right">
        <p id="time">00:00:00</p>
        <p id="date">--</p>
      </div>
    </div>

    <!-- NPK Cards -->
    <div class="card npk-card">
      <div class="card-header"><span>Nitrogen (N)</span><i class="fa-solid fa-seedling ic-n"></i></div>
      <h2 class="card-value" id="valN">--<span class="unit">mg/kg</span></h2>
      <div class="card-footer footer-row"><span>Sensor: Labart LNPK-101</span><span class="npk-err">OK</span></div>
    </div>
    <div class="card npk-card">
      <div class="card-header"><span>Phosphorus (P)</span><i class="fa-solid fa-seedling ic-p"></i></div>
      <h2 class="card-value" id="valP">--<span class="unit">mg/kg</span></h2>
      <div class="card-footer footer-row"><span>Sensor: Labart LNPK-101</span><span class="npk-err">OK</span></div>
    </div>
    <div class="card npk-card">
      <div class="card-header"><span>Potassium (K)</span><i class="fa-solid fa-seedling ic-k"></i></div>
      <h2 class="card-value" id="valK">--<span class="unit">mg/kg</span></h2>
      <div class="card-footer footer-row"><span>Sensor: Labart LNPK-101</span><span class="npk-err">OK</span></div>
    </div>

    <!-- Moisture Card -->
    <div class="card sensor-card">
      <div class="card-header"><span>Soil Moisture</span><i class="fa-solid fa-water ic-moist"></i></div>
      <h2 class="card-value" id="valMoist">--<span class="unit">%</span></h2>
      <div class="card-footer footer-row"><span>Crowtail-Capacitive Moisture V2.0</span><span id="moistRaw">Raw: --</span></div>
    </div>

    <!-- DHT11 Temp Card -->
    <div class="card sensor-card">
      <div class="card-header"><span>Temperature</span><i class="fa-solid fa-temperature-half ic-temp"></i></div>
      <h2 class="card-value" id="valTemp">--<span class="unit">&#8451;</span></h2>
      <div class="card-footer">Sensor: DHT11</div>
    </div>

    <!-- DHT11 Humidity Card -->
    <div class="card sensor-card">
      <div class="card-header"><span>Humidity</span><i class="fa-solid fa-droplet ic-hum"></i></div>
      <h2 class="card-value" id="valHum">--<span class="unit">%</span></h2>
      <div class="card-footer">Sensor: DHT11</div>
    </div>

    <!-- Calibration Card -->
    <div class="card calib-card">
      <div class="card-header" style="margin-bottom:10px"><span>Calibration: Save Reading</span><i class="fa-solid fa-flask ic-calib" style="color:var(--accent-calib)"></i></div>
      <div class="calib-row">
        <input type="text" id="sampleName" placeholder="Enter sample name (e.g., lab-soil-1)" />
        <button id="btnCalibrate"><i class="fa-solid fa-save"></i> Save Reading</button>
        <button id="btnOpenSheet" style="background:var(--bg-card);color:var(--text-main);border:1px solid var(--border-color)"><i class="fa-solid fa-table"></i> View Sheet</button>
      </div>
      <div id="calibMsg"></div>
    </div>

    <!-- V3 Model Test Section -->
    <div class="v3-section">
      <div class="v3-controls">
        <span style="font-weight:600;color:var(--accent-calib)">V3 Model Test</span>
        <input type="text" id="v3SampleName" placeholder="Lab sample name (e.g., T5, T15)" />
        <button class="btn-set" id="btnV3Set">SET</button>
        <button class="btn-save" id="btnV3Save">SAVE</button>
        <span id="v3Status" style="font-size:0.85rem;color:var(--text-muted)"></span>
      </div>

      <!-- Model 1: Simple Linear -->
      <div class="v3-model-card" id="cardM1">
        <h3>M1: Simple Linear</h3>
        <div class="v3-row"><span class="v3-label">N</span><span class="v3-val" id="m1_N">--</span></div>
        <div class="v3-row"><span class="v3-label">P</span><span class="v3-val" id="m1_P">--</span></div>
        <div class="v3-row"><span class="v3-label">K</span><span class="v3-val" id="m1_K">--</span></div>
        <div class="version-label">Error %</div>
        <div class="v3-row"><span class="v3-label">N err</span><span class="v3-err" id="m1_N_err">--</span></div>
        <div class="v3-row"><span class="v3-label">P err</span><span class="v3-err" id="m1_P_err">--</span></div>
        <div class="v3-row"><span class="v3-label">K err</span><span class="v3-err" id="m1_K_err">--</span></div>
      </div>

      <!-- Model 2: Linear + Moisture -->
      <div class="v3-model-card" id="cardM2">
        <h3>M2: Linear + Moisture</h3>
        <div class="v3-row"><span class="v3-label">N</span><span class="v3-val" id="m2_N">--</span></div>
        <div class="v3-row"><span class="v3-label">P</span><span class="v3-val" id="m2_P">--</span></div>
        <div class="v3-row"><span class="v3-label">K</span><span class="v3-val" id="m2_K">--</span></div>
        <div class="version-label">Error %</div>
        <div class="v3-row"><span class="v3-label">N err</span><span class="v3-err" id="m2_N_err">--</span></div>
        <div class="v3-row"><span class="v3-label">P err</span><span class="v3-err" id="m2_P_err">--</span></div>
        <div class="v3-row"><span class="v3-label">K err</span><span class="v3-err" id="m2_K_err">--</span></div>
      </div>

      <!-- Model 4: Power Law -->
      <div class="v3-model-card" id="cardM4">
        <h3>M4: Power Law</h3>
        <div class="v3-row"><span class="v3-label">N</span><span class="v3-val" id="m4_N">--</span></div>
        <div class="v3-row"><span class="v3-label">P</span><span class="v3-val" id="m4_P">--</span></div>
        <div class="v3-row"><span class="v3-label">K</span><span class="v3-val" id="m4_K">--</span></div>
        <div class="version-label">Error %</div>
        <div class="v3-row"><span class="v3-label">N err</span><span class="v3-err" id="m4_N_err">--</span></div>
        <div class="v3-row"><span class="v3-label">P err</span><span class="v3-err" id="m4_P_err">--</span></div>
        <div class="v3-row"><span class="v3-label">K err</span><span class="v3-err" id="m4_K_err">--</span></div>
      </div>
    </div>

    <!-- Chart Card -->
    <div class="card chart-card">
      <div class="card-header" style="margin-bottom:16px"><span>Trends (from Google Sheets)</span><i class="fa-solid fa-chart-line ic-moist"></i></div>
      <div style="position:relative; height:90%; width:100%"><canvas id="trendChart"></canvas></div>
    </div>
  </div>

  <script>
    // --- Google Script URL (must match config.h LOG_SCRIPT_URL) ---
    const LOG_SCRIPT_URL = "https://script.google.com/macros/s/YOUR_LOG_SCRIPT_ID/exec";

    // --- Clock ---
    function updateClock() {
      const now = new Date();
      document.getElementById("time").innerText = now.toLocaleTimeString("en-US", { hour12: false });
      document.getElementById("date").innerText = now.toLocaleDateString("en-US", { weekday: "short", year: "numeric", month: "long", day: "numeric" });
    }
    setInterval(updateClock, 1000); updateClock();

    // --- Stores full cloud data (like weather_station's fullCloudData) ---
    let fullCloudData = { labels: [], n: [], p: [], k: [], moisture: [] };

    // --- Chart.js Setup ---
    const ctx = document.getElementById("trendChart").getContext("2d");
    Chart.defaults.color = "#888891";
    Chart.defaults.font.family = "'Inter', sans-serif";

    const trendChart = new Chart(ctx, {
      type: "line",
      data: { labels: [], datasets: [
        { label: "N (mg/kg)", data: [], borderColor: "#ff8a65", borderWidth: 2, tension: 0.3, fill: false, yAxisID: "y" },
        { label: "P (mg/kg)", data: [], borderColor: "#81c784", borderWidth: 2, tension: 0.3, fill: false, yAxisID: "y" },
        { label: "K (mg/kg)", data: [], borderColor: "#4fc3f7", borderWidth: 2, tension: 0.3, fill: false, yAxisID: "y" },
        { label: "Moisture (%)", data: [], borderColor: "#ce93d8", borderWidth: 2, tension: 0.3, fill: false, yAxisID: "y1" }
      ]},
      options: {
        responsive: true, maintainAspectRatio: false,
        interaction: { mode: "index", intersect: false },
        scales: {
          x: { grid: { display: false } },
          y: { type: "linear", display: true, position: "left", title: { display: true, text: "mg/kg" }, grid: { color: "rgba(255,255,255,0.05)" } },
          y1: { type: "linear", display: true, position: "right", title: { display: true, text: "%" }, min: 0, max: 100, grid: { display: false } }
        },
        plugins: { legend: { position: "top", align: "start", labels: { usePointStyle: true, boxWidth: 8 } } }
      }
    });

    // --- Fetch Live Data ---
    async function fetchSensorData() {
      try {
        const res = await fetch("/api/data");
        const d = await res.json();
        document.getElementById("valN").innerHTML = `${d.n}<span class="unit">mg/kg</span>`;
        document.getElementById("valP").innerHTML = `${d.p}<span class="unit">mg/kg</span>`;
        document.getElementById("valK").innerHTML = `${d.k}<span class="unit">mg/kg</span>`;
        document.getElementById("valMoist").innerHTML = `${d.moisture}<span class="unit">%</span>`;
        document.getElementById("moistRaw").innerText = `Raw: ${d.moistureRaw}`;

        // NPK error flag on all three cards
        const errOk = d.npkError === 0;
        const errText = errOk ? "OK" : "ERR";
        const errClass = errOk ? "npk-err-ok" : "npk-err-bad";
        document.querySelectorAll(".npk-err").forEach(el => {
          el.innerText = errText;
          el.className = "npk-err " + errClass;
        });

        const temp = isNaN(d.dhtTemp) ? "--" : d.dhtTemp.toFixed(1);
        const hum  = isNaN(d.dhtHum)  ? "--" : d.dhtHum.toFixed(1);
        document.getElementById("valTemp").innerHTML = isNaN(d.dhtTemp)
          ? `--<span class="unit">&#8451;</span>`
          : `${temp}<span class="unit">&#8451;</span>`;
        document.getElementById("valHum").innerHTML = isNaN(d.dhtHum)
          ? `--<span class="unit">%</span>`
          : `${hum}<span class="unit">%</span>`;
      } catch (e) { console.log("Waiting for ESP32..."); }
    }

    // --- Fetch Cloud History (direct from Google, like weather_station) ---
    async function fetchHistory() {
      try {
        const response = await fetch(LOG_SCRIPT_URL);
        const history = await response.json();

        if (history.error) { console.log("Google: " + history.error); return; }

        // Save full payload locally (like weather_station's fullCloudData)
        fullCloudData = history;
        updateChartDisplay();
      } catch (error) { console.log("Error fetching history", error); }
    }

    // --- Apply data to chart (last 24 points = 2 hours) ---
    function updateChartDisplay() {
      if (!fullCloudData.labels || fullCloudData.labels.length === 0) return;

      const MAX = 24;
      var lbls = fullCloudData.labels.slice(-MAX);
      var nArr = (fullCloudData.n || []).slice(-MAX);
      var pArr = (fullCloudData.p || []).slice(-MAX);
      var kArr = (fullCloudData.k || []).slice(-MAX);
      var mArr = (fullCloudData.moisture || []).slice(-MAX);

      // Format timestamps
      const labels = lbls.map(t => {
        const d = new Date(t);
        return d.toLocaleTimeString("en-US", { hour12: false, hour: "2-digit", minute: "2-digit" });
      });

      trendChart.data.labels = labels;
      trendChart.data.datasets[0].data = nArr;
      trendChart.data.datasets[0].spanGaps = true;
      trendChart.data.datasets[1].data = pArr;
      trendChart.data.datasets[1].spanGaps = true;
      trendChart.data.datasets[2].data = kArr;
      trendChart.data.datasets[2].spanGaps = true;
      trendChart.data.datasets[3].data = mArr;
      trendChart.data.datasets[3].spanGaps = true;

      trendChart.update();
    }

    // --- Calibration Button ---
    document.getElementById("btnCalibrate").addEventListener("click", async () => {
      const name = document.getElementById("sampleName").value.trim();
      const msgEl = document.getElementById("calibMsg");

      if (!name) {
        msgEl.className = "calib-err";
        msgEl.innerText = "Enter a sample name before saving.";
        return;
      }

      msgEl.className = "";
      msgEl.innerText = "Saving...";

      try {
        const res = await fetch("/api/calibrate", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ name: name })
        });
        const result = await res.json();

        if (res.ok && result.status === "ok") {
          msgEl.className = "calib-ok";
          msgEl.innerText = "Reading saved to calibration sheet.";
          document.getElementById("sampleName").value = "";
        } else {
          msgEl.className = "calib-err";
          msgEl.innerText = "Error: " + (result.msg || "Unknown error");
        }
      } catch (e) {
        msgEl.className = "calib-err";
        msgEl.innerText = "Network error. Is ESP32 reachable?";
      }
    });

    // --- Open Calibration Sheet in new tab ---
    const CALIB_SHEET_URL = "https://docs.google.com/spreadsheets/d/YOUR_CALIBRATION_SHEET_ID/edit";
    document.getElementById("btnOpenSheet").addEventListener("click", () => {
      window.open(CALIB_SHEET_URL, "_blank");
    });

    // --- Init ---
    fetchSensorData();
    fetchHistory();
    setInterval(fetchSensorData, 5000);
    setInterval(fetchHistory, 300000);

    // --- V3 Model Test ---

    let v3Selected = false;

    // Update all 3 model cards with predictions + errors
    async function v3Update() {
      try {
        const res = await fetch("/api/v3/predictions");
        const d = await res.json();

        const models = ["m1","m2","m4"];
        const hasErr = d.npkError !== 0;

        models.forEach(m => {
          const num = m === "m1" ? 1 : (m === "m2" ? 2 : 4);

          if (hasErr || !d[m]) {
            document.getElementById(`m${num}_N`).innerText = "ERR";
            document.getElementById(`m${num}_P`).innerText = "ERR";
            document.getElementById(`m${num}_K`).innerText = "ERR";
          } else {
            document.getElementById(`m${num}_N`).innerText = d[m].n.toFixed(0) + " mg/kg";
            document.getElementById(`m${num}_P`).innerText = d[m].p.toFixed(0) + " mg/kg";
            document.getElementById(`m${num}_K`).innerText = d[m].k.toFixed(0) + " mg/kg";
          }
        });

        // Errors: only show if sample selected AND sensor OK
        if (d.selected && d.err && !hasErr) {
          v3Selected = true;
          ["m1","m2","m4"].forEach(m => {
            const num = m === "m1" ? 1 : (m === "m2" ? 2 : 4);
            v3SetErr(`m${num}_N_err`, d.err[m].n);
            v3SetErr(`m${num}_P_err`, d.err[m].p);
            v3SetErr(`m${num}_K_err`, d.err[m].k);
          });
          document.getElementById("v3Status").innerHTML =
            `<span style="color:#81c784">Lab ${d.selected}: N=${d.lab.n.toFixed(0)} P=${d.lab.p.toFixed(0)} K=${d.lab.k.toFixed(0)} mg/kg</span>`;
        } else if (!d.selected) {
          v3Selected = false;
          v3ClearErrors();
        }
      } catch(e) { console.log("V3 update waiting..."); }
    }

    function v3SetErr(id, pct) {
      const el = document.getElementById(id);
      if (el) {
        el.innerText = pct.toFixed(1) + "%";
        el.className = Math.abs(pct) < 10 ? "v3-err v3-err-ok" : "v3-err v3-err-neg";
      }
    }

    function v3ClearErrors() {
      ["N","P","K"].forEach(nut => {
        [1,2,4].forEach(m => {
          let el = document.getElementById(`m${m}_${nut}_err`);
          if (el) { el.innerText = "--"; el.className = "v3-err"; }
        });
      });
      document.getElementById("v3Status").innerText = "";
    }

    // SET button — blank = clear, wrong = clear errors, valid = select
    document.getElementById("btnV3Set").addEventListener("click", async () => {
      const name = document.getElementById("v3SampleName").value.trim().toUpperCase();

      if (!name) {
        // Blank field: clear selection + clear errors
        await fetch("/api/v3/test", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ name: "" })
        });
        v3ClearErrors();
        v3Selected = false;
        document.getElementById("v3Status").innerText = "";
        return;
      }

      try {
        const res = await fetch("/api/v3/test", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ name: name })
        });
        const result = await res.json();
        if (result.status === "ok") {
          document.getElementById("v3Status").innerText = "Selected: " + name;
          document.getElementById("v3Status").style.color = "var(--accent-calib)";
          v3Update();
        } else {
          v3ClearErrors();
          v3Selected = false;
          document.getElementById("v3Status").innerText = "Error: " + result.msg;
          document.getElementById("v3Status").style.color = "#ef5350";
        }
      } catch(e) {
        document.getElementById("v3Status").innerText = "Network error";
      }
    });

    // SAVE button
    document.getElementById("btnV3Save").addEventListener("click", async () => {
      const msgEl = document.getElementById("v3Status");
      if (!v3Selected) {
        msgEl.innerText = "Select a sample first";
        msgEl.style.color = "#ef5350";
        return;
      }
      msgEl.innerText = "Saving...";
      msgEl.style.color = "var(--accent-calib)";
      try {
        const res = await fetch("/api/v3/save", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ name: document.getElementById("v3SampleName").value.trim().toUpperCase() })
        });
        const result = await res.json();
        if (result.status === "ok") {
          msgEl.innerText = "Saved to error log sheet";
          msgEl.style.color = "#81c784";
        } else {
          msgEl.innerText = "Error: " + result.msg;
          msgEl.style.color = "#ef5350";
        }
      } catch(e) {
        msgEl.innerText = "Network error";
        msgEl.style.color = "#ef5350";
      }
    });

    // Auto-refresh predictions every 5s
    setInterval(v3Update, 5000);
  </script>
</body>
</html>
)rawliteral";

#endif
