# V3 Calibration — NPK Sensor Regression Models

This folder contains the data and scripts used to derive the calibration
coefficients in `src/coefficients.h`. Only the v3 calibration revision is kept
here; it is the one deployed in firmware.

## Data

- `org_data/npk_sensor_data2.csv`: 61 raw readings from 10 soil samples
  (`S-5, S-6, S-8, S-9, S-12, S-13, S-14, S-15, S-18, S-21`), measured with the
  Labart LNPK-101 sensor at several moisture levels.
- `org_data/soil_treatment_lab_data.csv`: laboratory reference values for 21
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

- **Weak predictions.** On unseen samples the simple linear model averaged
  14.6 % (N), 18.6 % (P) and 12.7 % (K) absolute error. Training errors are
  lower, but predictions are nearly constant: seven of the ten samples had
  maximum-moisture nitrogen readings of 21–27 mg/kg while their lab nitrogen
  values ranged from 67 to 138 mg/kg, and potassium predictions cluster around
  124–129 mg/kg while actual values range from 100 to 163.
- **Small dataset.** The raw dataset is only 61 readings across 10 samples. The
  linear slopes are negative and power-law exponents are near zero; treat
  predictions as rough empirical estimates, not lab-grade measurements.
- **Interpolation rejected.** Interpolating the sparse moisture readings to a
  regular grid (PCHIP) was tried and rejected: interpolation invents data
  points and made the fits look better than the raw evidence supports. Firmware
  uses the raw-data models only; the interpolated CSVs and `i` coefficient
  variants are kept for completeness.
- **The limitation is physical, not mathematical.** The ISE sensor measures
  dissolved, plant-available ions in the soil solution, while the laboratory
  reference measures total nutrients extracted from both dissolved and bound
  forms. The ratio between the two varies with organic matter, clay content,
  pH, fertilization history and microbial activity (factors the sensor does
  not measure), so sensor readings do not uniquely determine lab nutrient
  values, and no regression model can fix that.

## Future work

The calibration methodology needs to change before a better fit is possible:

1. **Solution calibration.** Validate the sensor in standard KNO3, KH2PO4 and
   KCl solutions (10, 50, 100, 500 ppm) to check the Nernst response, operating
   range, detection limit and electrode cross-interference before soil tests.
2. **Moisture standardization.** Measure all samples at the same moisture
   condition using the saturated-paste method.
3. **Available-nutrient references.** Compare against lab tests of available
   nutrients (KCl-extractable N, Olsen/Bray P, ammonium-acetate-extractable K)
   rather than total nutrients; that is the nutrient pool the sensor actually
   detects.
4. **Larger dataset.** Collect at least 20–30 diverse soils spanning organic
   matter, texture and pH.
5. **Two-phase calibration.** In the lab phase, validate the sensor and use
   saturated paste plus available-nutrient references to fit the model. In the
   field phase, apply moisture correction followed by the calibration model to
   estimate lab-equivalent available nutrient concentrations.

## Reproduce

Requires Python 3 with numpy, and gnuplot for plots:

```bash
cd v3
python3 calibrate.py            # regenerates coefficients.json/.h, interpolated_data/, plots/
python3 model_fitting_code.py   # prints the least-squares fits step by step
```

`v3/coefficients.h` is what firmware includes as `src/coefficients.h`.
`v3/plots/` is generated and gitignored.
