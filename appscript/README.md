# Google Apps Script Backends

These three Google Apps Script files are the cloud side of the soil monitor.
Each one lives **inside a Google Sheet** (container-bound) and is deployed as a
Web App, which gives you an HTTPS URL. The ESP32 (and the dashboard, for
history) POSTs JSON to that URL, and the script appends the values as a new row
on that sheet.

| Script | Sheet | Traffic | What the script does |
|---|---|---|---|
| `appscript_auto_log.js` | Auto-Log | ESP32 POST every 5 min; browser GET | `doPost` appends 7 values. `doGet` returns the last up-to-30 rows as JSON for the dashboard chart |
| `appscript_calibration.js` | Calibration | Dashboard POST on "Save Reading" | `doPost` appends timestamp, sample name, N/P/K, moisture. `doGet` returns all rows as JSON |
| `appscript_error_log.js` | V3 Error Log | Dashboard POST on V3 "SAVE" | `doPost` appends the 26-column V3 model comparison row |

## 1. Create the sheets and header rows

Create three Google Sheets (one per script) and put the matching header row in
**row 1** of each sheet. The scripts append data starting at row 2, and the
auto-log `doGet` expects row 1 to be the header.

Each table below shows the columns in order. To populate a sheet quickly: click
the **copy button** on the code block under the table (the headers are
tab-separated there) and paste into cell **A1** — Google Sheets splits tabs
into columns automatically. On narrow screens the tables scroll horizontally.

### Auto-Log sheet (`appscript_auto_log.js`)

| Timestamp | N (mg/kg) | P (mg/kg) | K (mg/kg) | Moisture (%) | DHT Temp | DHT Hum |
|---|---|---|---|---|---|---|

```tsv
Timestamp	N (mg/kg)	P (mg/kg)	K (mg/kg)	Moisture (%)	DHT Temp	DHT Hum
```

### Calibration sheet (`appscript_calibration.js`)

| Timestamp | Sample Name | N (mg/kg) | P (mg/kg) | K (mg/kg) | Moisture (%) |
|---|---|---|---|---|---|

```tsv
Timestamp	Sample Name	N (mg/kg)	P (mg/kg)	K (mg/kg)	Moisture (%)
```

### V3 Error Log sheet (`appscript_error_log.js`)

| Timestamp | Sample Name | Lab N | Raw N | Linear N | Linear N Err% | MoistLin N | MoistLin N Err% | Power N | Power N Err% | Lab P | Raw P | Linear P | Linear P Err% | MoistLin P | MoistLin P Err% | Power P | Power P Err% | Lab K | Raw K | Linear K | Linear K Err% | MoistLin K | MoistLin K Err% | Power K | Power K Err% |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|

```tsv
Timestamp	Sample Name	Lab N	Raw N	Linear N	Linear N Err%	MoistLin N	MoistLin N Err%	Power N	Power N Err%	Lab P	Raw P	Linear P	Linear P Err%	MoistLin P	MoistLin P Err%	Power P	Power P Err%	Lab K	Raw K	Linear K	Linear K Err%	MoistLin K	MoistLin K Err%	Power K	Power K Err%
```

## 2. Paste the script into the sheet

1. Open the sheet, then **Extensions → Apps Script**. (The script must be
   created from the sheet so it is bound to it — `getActiveSpreadsheet()` reads
   the sheet the script is attached to.)
2. Delete the default `myFunction() {}` if present.
3. Paste the contents of the matching `.js` file from this folder.
4. Save (Ctrl+S). The project name is up to you.

## 3. Deploy as a Web App

1. **Deploy → New deployment**
2. Select type **Web app** (gear icon next to "Select type").
3. Settings:
   - **Execute as**: `Me`
   - **Who has access**: `Anyone` (the ESP32 has no Google login)
4. Click **Deploy**. The first time, authorize access: choose your account →
   "Google hasn't verified this app" → **Advanced → Go to project (unsafe) →
   Allow** (the script is your own).
5. Copy the **Web app URL** — it looks like
   `https://script.google.com/macros/s/AKfy.../exec`.

### What you get back

- Each deployment gives you one **Web app URL** (it must end in `/exec`; the
  `/dev` URL only works while you are logged in and is not used by the ESP32).
- The **Auto-Log** script's URL is also used by the ESP32 (`/api/history` proxy)
  and by the browser directly for the trend chart.
- The **Calibration** sheet additionally needs a share link for the dashboard's
  **View Sheet** button: Share → General access "Anyone with the link" →
  Viewer → Copy link.

## 4. Wire the URLs into the firmware

Paste the three deployment URLs into `src/config.h`:

| Script | `config.h` constant |
|---|---|
| `appscript_auto_log.js` | `LOG_SCRIPT_URL` |
| `appscript_calibration.js` | `CALIBRATION_SCRIPT_URL` |
| `appscript_error_log.js` | `ERR_LOG_SCRIPT_URL` |

Also update **`src/webpage.h`**:
- `LOG_SCRIPT_URL` — same Auto-Log URL as in `config.h` (the dashboard JavaScript
  fetches history directly from Google, so it has its own copy of the URL)
- `CALIB_SHEET_URL` — the Calibration sheet share link for the "View Sheet" button

> The repository ships with placeholder URLs. Keep the real ones out of git —
> anyone with a `/exec` URL can append rows to your sheet.

## Requests and responses

| Script | Request | Payload keys (POST) | Response |
|---|---|---|---|
| auto_log | POST | `n, p, k, moisture, dhtTemp, dhtHum` | text `OK` (or `Error: ...`) |
| auto_log | GET | — | JSON `{"labels":[...],"n":[...],"p":[...],"k":[...],"moisture":[...]}` (last ≤30 rows), or `{"error":"No data yet"}` |
| calibration | POST | `timestamp, name, n, p, k, moisture` | JSON `{"status":"ok"}` |
| calibration | GET | — | JSON array of all calibration rows |
| error_log | POST | 26 keys: `timestamp, sample_name`, then for each nutrient (`n`, `p`, `k`) `lab_*`, `raw_*`, `linear_*`, `linear_*_err`, `moistlin_*`, `moistlin_*_err`, `power_*`, `power_*_err` | text `OK` (or `Error: ...`) |

You can smoke-test a deployment from a terminal (replace the URL):

```bash
curl -X POST -H 'Content-Type: application/json' \
  -d '{"n":48,"p":22,"k":131,"moisture":64,"dhtTemp":27.4,"dhtHum":58}' \
  "https://script.google.com/macros/s/YOUR_LOG_SCRIPT_ID/exec"
```

## Redeploying after edits

After you change a script, the existing URL keeps serving the old code until you
publish a new version: **Deploy → Manage deployments → edit (pencil icon) →
Version: New version → Deploy**. This keeps the same `/exec` URL. Creating a
"New deployment" instead produces a **different** URL that you must re-paste
into `config.h` / `webpage.h`.

## Minimal permissions

The scripts are simple container-bound scripts; Google shows the usual
"unverified app" warning because they run under your own account. Review the
code above if you want to confirm what they touch: only
`SpreadsheetApp.getActiveSpreadsheet()` and `ContentService`.
