// ============================================================
// Apps Script for SOIL MONITOR — V3 Error Logging Sheet
// ============================================================
// This script handles doPost(e): ESP32 sends model prediction
// data + error% when user clicks SAVE on the dashboard.
//
// Deploy as a Web App (Execute as: "Me", Access: "Anyone")
// then paste the deployment URL into config.h as ERR_LOG_SCRIPT_URL.
// ============================================================
//
// Sheet headers (create these in Row 1):
// Timestamp | Sample Name | Lab N | Raw N | Linear N | Linear N Err% | MoistLin N | MoistLin N Err% | Power N | Power N Err% | Lab P | Raw P | Linear P | Linear P Err% | MoistLin P | MoistLin P Err% | Power P | Power P Err% | Lab K | Raw K | Linear K | Linear K Err% | MoistLin K | MoistLin K Err% | Power K | Power K Err%

function doPost(e) {
  try {
    var sheet = SpreadsheetApp.getActiveSpreadsheet().getActiveSheet();
    var data = JSON.parse(e.postData.contents);

    sheet.appendRow([
      data.timestamp,
      data.sample_name,
      data.lab_n,
      data.raw_n,
      data.linear_n,
      data.linear_n_err,
      data.moistlin_n,
      data.moistlin_n_err,
      data.power_n,
      data.power_n_err,
      data.lab_p,
      data.raw_p,
      data.linear_p,
      data.linear_p_err,
      data.moistlin_p,
      data.moistlin_p_err,
      data.power_p,
      data.power_p_err,
      data.lab_k,
      data.raw_k,
      data.linear_k,
      data.linear_k_err,
      data.moistlin_k,
      data.moistlin_k_err,
      data.power_k,
      data.power_k_err
    ]);

    return ContentService.createTextOutput("OK");
  } catch (error) {
    return ContentService.createTextOutput("Error: " + error.toString());
  }
}
