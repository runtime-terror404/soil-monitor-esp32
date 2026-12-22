// ============================================================
// Apps Script for SOIL MONITOR — Calibration Sheet
// ============================================================
// This script handles ONLY doPost(e): the dashboard calibration
// button sends sample name + current sensor readings.
//
// Deploy this as a Web App (Execute as: "Me", Access: "Anyone")
// then paste the deployment URL into config.h as CALIBRATION_SCRIPT_URL.
// ============================================================

function doPost(e) {
  try {
    var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
    var data = JSON.parse(e.postData.contents);

    sheet.appendRow([
      data.timestamp,    // Sent by ESP32 (YYYY-MM-DD HH:MM:SS)
      data.name,         // Sample name entered by user
      data.n,            // N mg/kg
      data.p,            // P mg/kg
      data.k,            // K mg/kg
      data.moisture      // Soil moisture %
    ]);

    return ContentService
      .createTextOutput(JSON.stringify({ status: "ok" }))
      .setMimeType(ContentService.MimeType.JSON);
  } catch (error) {
    return ContentService
      .createTextOutput(JSON.stringify({ status: "error", msg: error.toString() }))
      .setMimeType(ContentService.MimeType.JSON);
  }
}

// Optional: GET to view calibration entries in browser
function doGet(e) {
  var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
  var lastRow = sheet.getLastRow();

  if (lastRow <= 1) {
    return ContentService
      .createTextOutput(JSON.stringify({ error: "No calibration data yet" }))
      .setMimeType(ContentService.MimeType.JSON);
  }

  var range = sheet.getRange(2, 1, lastRow - 1, 6);
  var values = range.getValues();

  var entries = [];
  for (var i = 0; i < values.length; i++) {
    entries.push({
      timestamp: values[i][0],
      name:      values[i][1],
      n:         values[i][2],
      p:         values[i][3],
      k:         values[i][4],
      moisture:  values[i][5]
    });
  }

  return ContentService
    .createTextOutput(JSON.stringify(entries))
    .setMimeType(ContentService.MimeType.JSON);
}
