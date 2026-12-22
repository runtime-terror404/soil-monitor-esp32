// ============================================================
// Apps Script for SOIL MONITOR — Auto-Logging Sheet
// ============================================================
// This script handles BOTH:
//   - doPost(e): ESP32 sends sensor data every 5 minutes
//   - doGet(e):  Dashboard fetches last 400 rows for Chart.js
//
// Deploy this as a Web App (Execute as: "Me", Access: "Anyone")
// then paste the deployment URL into config.h as LOG_SCRIPT_URL.
// ============================================================

function doPost(e) {
  try {
    var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
    var data = JSON.parse(e.postData.contents);
    var timestamp = new Date();

    sheet.appendRow([
      timestamp,
      data.n,
      data.p,
      data.k,
      data.moisture,
      data.dhtTemp,
      data.dhtHum
    ]);

    return ContentService.createTextOutput("OK");
  } catch (error) {
    return ContentService.createTextOutput("Error: " + error.toString());
  }
}

function doGet(e) {
  var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
  var lastRow = sheet.getLastRow();

  if (lastRow <= 1) {
    return ContentService
      .createTextOutput(JSON.stringify({ error: "No data yet" }))
      .setMimeType(ContentService.MimeType.JSON);
  }

  // Fetch last 30 rows (25 five-min intervals = ~2 hours + buffer)
  var rowsToFetch = Math.min(30, lastRow - 1);
  // Columns: A=Timestamp, B=N, C=P, D=K, E=Moisture, F=DHT-Temp, G=DHT-Hum
  var dataRange = sheet.getRange(lastRow - rowsToFetch + 1, 1, rowsToFetch, 7);
  var rawData = dataRange.getValues();

  var result = { labels: [], n: [], p: [], k: [], moisture: [] };

  for (var i = 0; i < rawData.length; i++) {
    result.labels.push(rawData[i][0]);           // Timestamp (col A)
    result.n.push(parseFloat(rawData[i][1]));     // N (col B)
    result.p.push(parseFloat(rawData[i][2]));     // P (col C)
    result.k.push(parseFloat(rawData[i][3]));     // K (col D)
    result.moisture.push(parseFloat(rawData[i][4])); // Moisture (col E)
  }

  return ContentService
    .createTextOutput(JSON.stringify(result))
    .setMimeType(ContentService.MimeType.JSON);
}
