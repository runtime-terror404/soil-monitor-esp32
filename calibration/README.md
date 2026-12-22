# V3 Calibration — NPK Sensor Regression Models

This folder contains the data and scripts used to derive the calibration
coefficients in `src/coefficients.h`. Only the v3 calibration revision is kept
here; it is the one deployed in firmware.

## Data

- `org_data/npk_sensor_data2.csv` — 61 raw readings from 10 soil samples
  (`S-5, S-6, S-8, S-9, S-12, S-13, S-14, S-15, S-18, S-21`), measured with the
  Labart LNPK-101 sensor at several moisture levels.
- `org_data/soil_treatment_lab_data.csv` — laboratory reference values for 21
  soil treatments (`T1`–`T21`). Sample `S-n` maps to treatment `Tn`.

Lab values are in kg/ha; the scripts convert to mg/kg by dividing by 2.24.
Phosphorus is compared as P2O5 and potassium as K2O (oxide forms reported by the
sensor).

## Models

`v3/calibrate.py` fits five regression models per nutrient (N, P, K), using both
raw and interpolated data. Numbering follows `src/coefficients.h`:

| Model | Form | In firmware? |
|---|---|---|
| M1 Simple Linear | `Lab = a*S + b` | yes — raw only (`model1r_*`) |
| M2 Linear + Moisture | `Lab = a*S + b*M + c` | yes — raw only (`model2r_*`) |
| M3 MM-Corrected | `corrected = S*(M+K)/M`, then linear | no |
| M4 Power Law | `Lab = a*S^b` | yes — raw only (`model4r_*`) |
| M5 Interaction | `Lab = a*S + b*M + c*S*M + d` | no |

**Numbering note:** `v3/model_fitting_code.py` walks through the same
least-squares fits but labels the power law "Model 3". That is Model 4 in
`calibrate.py` and `src/coefficients.h`.

## Limitations (read before trusting outputs)

- The raw dataset is small: 61 readings across 10 samples. The fits are weak:
  linear slopes are negative and power-law exponents are near zero. Treat the
  predictions as rough empirical estimates, not lab-grade measurements.
- Interpolating the sparse moisture readings to a regular grid (PCHIP) was
  tried and rejected: interpolation invents data points and made the fits look
  better than the raw evidence supports. Firmware uses the raw-data models
  only; the interpolated CSVs and `i` coefficient variants are kept for
  completeness.
- The ISE sensor responds to dissolved (plant-available) ions while the lab
  reference is a total-nutrient digest — they are not the same quantity, which
  likely explains the poor fit.

## Reproduce

Requires Python 3 with numpy, and gnuplot for plots:

```bash
cd v3
python3 calibrate.py            # regenerates coefficients.json/.h, interpolated_data/, plots/
python3 model_fitting_code.py   # prints the least-squares fits step by step
```

`v3/coefficients.h` is what firmware includes as `src/coefficients.h`.
`v3/plots/` is generated and gitignored.
