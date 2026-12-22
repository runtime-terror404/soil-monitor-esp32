"""v3: Linear calibration equations for ESP32 deployment.

Fits 5 regression models on both raw and interpolated sensor data,
for all 3 nutrients (N, P, K). Outputs C header + JSON + plots.

Run: python3 v3/calibrate.py
"""

import csv
import json
import os
import subprocess
import sys
import tempfile
from collections import defaultdict

import numpy as np

# ── Config ────────────────────────────────────────────────────
SAMPLES = ["S-5", "S-6", "S-8", "S-9", "S-12", "S-13", "S-14", "S-15", "S-18", "S-21"]
MAPPING = {f"S-{n}": f"T{n}" for n in [5, 6, 8, 9, 12, 13, 14, 15, 18, 21]}
NUTRIENTS = ["N", "P", "K"]
LAB_COLS = {"N": "N", "P": "P2O5", "K": "K2O"}
COLORS = {"N": "#2196F3", "P": "#4CAF50", "K": "#FF9800"}
Y_LABELS = {"N": "Nitrogen (mg/kg)", "P": "Phosphorus (mg/kg)", "K": "Potassium (mg/kg)"}

THIS_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(THIS_DIR)
INTERP_DIR = os.path.join(THIS_DIR, "interpolated_data")
PLOTS_DIR = os.path.join(THIS_DIR, "plots", "interpolation")
os.makedirs(INTERP_DIR, exist_ok=True)
os.makedirs(PLOTS_DIR, exist_ok=True)

KGS = 2.24  # kg/ha → mg/kg


# ═══════════════════════════════════════════════════════════════
# PCHIP INTERPOLATION  (same as interpolate.py)
# ═══════════════════════════════════════════════════════════════

def pchip_coefficients(x, y):
    n = len(x) - 1
    if n == 0:
        return np.array([y[0]]), np.array([0.0]), np.array([0.0]), np.array([0.0])
    h = np.diff(x)
    delta = np.diff(y) / h
    dk = np.zeros(n + 1)
    for k in range(1, n):
        if delta[k - 1] * delta[k] <= 0:
            dk[k] = 0
        else:
            w1, w2 = 2 * h[k] + h[k - 1], h[k] + 2 * h[k - 1]
            dk[k] = (w1 + w2) / (w1 / delta[k - 1] + w2 / delta[k])
    if n >= 2:
        dk[0] = ((2 * h[0] + h[1]) * delta[0] - h[0] * delta[1]) / (h[0] + h[1])
        if dk[0] * delta[0] < 0: dk[0] = 0
        elif delta[0] * delta[1] <= 0 and abs(dk[0]) > 3 * abs(delta[0]): dk[0] = 3 * delta[0]
        dk[n] = ((2 * h[n - 1] + h[n - 2]) * delta[n - 1] - h[n - 1] * delta[n - 2]) / (h[n - 1] + h[n - 2])
        if dk[n] * delta[n - 1] < 0: dk[n] = 0
        elif delta[n - 1] * delta[n - 2] <= 0 and abs(dk[n]) > 3 * abs(delta[n - 1]): dk[n] = 3 * delta[n - 1]
    else:
        dk[0] = delta[0]; dk[n] = delta[0]
    a = y[:-1]; b = dk[:-1]
    c = np.zeros(n); d_coeff = np.zeros(n)
    for i in range(n):
        c[i] = (3 * delta[i] - 2 * dk[i] - dk[i + 1]) / h[i]
        d_coeff[i] = (dk[i] + dk[i + 1] - 2 * delta[i]) / (h[i] ** 2)
    return a, b, c, d_coeff


def evaluate_spline(x_eval, x_knots, a, b, c, d):
    result = np.full(len(x_eval), np.nan)
    n_segments = len(x_knots) - 1
    for j, xv in enumerate(x_eval):
        if xv < x_knots[0] or xv > x_knots[-1]: continue
        if xv == x_knots[-1]:
            i, dt = n_segments - 1, xv - x_knots[-2]
        else:
            i = np.searchsorted(x_knots, xv) - 1
            if i >= n_segments: i = n_segments - 1
            dt = xv - x_knots[i]
        result[j] = a[i] + b[i] * dt + c[i] * dt**2 + d[i] * dt**3
    return result


def interpolate_sample(readings, nutrient):
    sorted_readings = sorted(readings, key=lambda r: r["moisture"])
    x_knots = np.array([r["moisture"] for r in sorted_readings])
    y_knots = np.array([r[nutrient] for r in sorted_readings])
    _, unique_idx = np.unique(x_knots, return_index=True)
    x_knots, y_knots = x_knots[unique_idx], y_knots[unique_idx]
    x_min, x_max = x_knots[0], x_knots[-1]
    y_min, y_max = y_knots[0], y_knots[-1]
    x_eval = np.arange(0, 101, 5)
    y_eval = np.zeros(len(x_eval))
    if len(x_knots) >= 2:
        a, b, c, d = pchip_coefficients(x_knots, y_knots)
    else:
        a = b = c = d = None
    for j, xv in enumerate(x_eval):
        if xv <= x_min:
            y_eval[j] = y_min * (xv / x_min) if x_min > 0 else y_min
        elif xv <= x_max:
            if a is not None:
                val = evaluate_spline(np.array([xv]), x_knots, a, b, c, d)[0]
                y_eval[j] = val if not np.isnan(val) else np.interp(xv, x_knots, y_knots)
            else:
                y_eval[j] = np.interp(xv, x_knots, y_knots)
        else:
            y_eval[j] = y_max
    y_eval = np.maximum(y_eval, 0)
    return x_eval, y_eval


# ═══════════════════════════════════════════════════════════════
# DATA LOADING
# ═══════════════════════════════════════════════════════════════

def load_sensor_data():
    path = os.path.join(ROOT_DIR, "org_data", "npk_sensor_data2.csv")
    by_sample = defaultdict(list)
    with open(path) as f:
        for r in csv.DictReader(f):
            s = r["Sample Name"]
            if s in SAMPLES:
                by_sample[s].append({
                    "moisture": float(r["Moisture (%)"]),
                    "N": float(r["N (mg/kg)"]),
                    "P": float(r["P (mg/kg)"]),
                    "K": float(r["K (mg/kg)"]),
                })
    return dict(by_sample)


def load_lab_data():
    path = os.path.join(ROOT_DIR, "org_data", "soil_treatment_lab_data.csv")
    lab = {}
    with open(path) as f:
        for r in csv.DictReader(f):
            lab[r["Treatment"]] = {
                "OC": float(r["OC %"]),
                "N": float(r["N kg/ha"]) / KGS,
                "P2O5": float(r["P2O5 kg/ha"]) / KGS,
                "K2O": float(r["K2O kg/ha"]) / KGS,
            }
    return lab


def build_raw_dataset(sensor_data, lab_data):
    """Each sensor reading paired with its sample's lab value."""
    rows = []
    for sample in SAMPLES:
        t = MAPPING[sample]
        l = lab_data[t]
        for r in sensor_data[sample]:
            rows.append({
                "sample": sample,
                "moisture": r["moisture"],
                "N_sen": r["N"], "P_sen": r["P"], "K_sen": r["K"],
                "N_lab": l["N"], "P_lab": l["P2O5"], "K_lab": l["K2O"],
            })
    return rows


def build_interp_dataset(interp_data, lab_data):
    """Each interpolated point (0-100% at 5% steps) paired with lab value."""
    rows = []
    for sample in SAMPLES:
        t = MAPPING[sample]
        l = lab_data[t]
        moisture = interp_data[sample]["moisture"]
        for i, m in enumerate(moisture):
            rows.append({
                "sample": sample,
                "moisture": m,
                "N_sen": interp_data[sample]["N"][i],
                "P_sen": interp_data[sample]["P"][i],
                "K_sen": interp_data[sample]["K"][i],
                "N_lab": l["N"], "P_lab": l["P2O5"], "K_lab": l["K2O"],
            })
    return rows


# ═══════════════════════════════════════════════════════════════
# MODEL FITTING
# ═══════════════════════════════════════════════════════════════

def fit_model1(X_sen, y):
    """Lab = a * Sensor + b"""
    A = np.column_stack([X_sen, np.ones(len(X_sen))])
    coeffs, _, _, _ = np.linalg.lstsq(A, y, rcond=None)
    return {"a": coeffs[0], "b": coeffs[1], "eqn": f"Lab = {coeffs[0]:.4f} * Sensor + {coeffs[1]:.4f}"}


def fit_model2(X_sen, X_moist, y):
    """Lab = a * Sensor + b * Moisture + c"""
    A = np.column_stack([X_sen, X_moist, np.ones(len(X_sen))])
    coeffs, _, _, _ = np.linalg.lstsq(A, y, rcond=None)
    return {"a": coeffs[0], "b": coeffs[1], "c": coeffs[2],
            "eqn": f"Lab = {coeffs[0]:.4f} * Sensor + {coeffs[1]:.4f} * Moisture + {coeffs[2]:.4f}"}


def fit_global_k(raw_dataset, nut):
    """Fit global Michaelis-Menten k for one nutrient."""
    sen_col = f"{nut}_sen"
    norm_pts = []
    for sample in SAMPLES:
        sample_pts = [(r["moisture"], r[sen_col]) for r in raw_dataset if r["sample"] == sample]
        vals = np.array([p[1] for p in sample_pts])
        vmax = np.max(vals)
        if vmax > 0:
            for m, v in sample_pts:
                norm_pts.append((m, v / vmax))
    moist_arr = np.array([p[0] for p in norm_pts])
    norm_arr = np.array([p[1] for p in norm_pts])
    best_k, best_mse = None, float("inf")
    for k in np.linspace(1, 100, 500):
        pred = moist_arr / (moist_arr + k)
        mse = np.mean((pred - norm_arr) ** 2)
        if mse < best_mse: best_mse, best_k = mse, k
    for k in np.linspace(max(1, best_k - 5), best_k + 5, 200):
        pred = moist_arr / (moist_arr + k)
        mse = np.mean((pred - norm_arr) ** 2)
        if mse < best_mse: best_mse, best_k = mse, k
    return best_k


def fit_model3(X_sen, X_moist, y, k):
    """corrected = Sensor * (Moisture + k) / Moisture, then Lab = a * corrected + b"""
    corrected = X_sen * (X_moist + k) / np.maximum(X_moist, 1.0)
    A = np.column_stack([corrected, np.ones(len(corrected))])
    coeffs, _, _, _ = np.linalg.lstsq(A, y, rcond=None)
    return {"a": coeffs[0], "b": coeffs[1], "k": k,
            "eqn": f"corrected = Sensor*(M+{k:.1f})/M; Lab = {coeffs[0]:.4f} * corrected + {coeffs[1]:.4f}"}


def fit_model4(X_sen, y):
    """Lab = a * Sensor^b  (power law via log transform)."""
    x_safe = np.maximum(X_sen, 0.1)
    log_x = np.log(x_safe)
    log_y = np.log(np.maximum(y, 0.1))
    A = np.column_stack([log_x, np.ones(len(log_x))])
    coeffs, _, _, _ = np.linalg.lstsq(A, log_y, rcond=None)
    b, log_a = coeffs[0], coeffs[1]
    a = np.exp(log_a)
    return {"a": a, "b": b, "eqn": f"Lab = {a:.4f} * Sensor^{b:.4f}"}


def fit_model5(X_sen, X_moist, y):
    """Lab = a*Sensor + b*Moisture + c*Sensor*Moisture + d"""
    interaction = X_sen * X_moist
    A = np.column_stack([X_sen, X_moist, interaction, np.ones(len(X_sen))])
    coeffs, _, _, _ = np.linalg.lstsq(A, y, rcond=None)
    return {"a": coeffs[0], "b": coeffs[1], "c": coeffs[2], "d": coeffs[3],
            "eqn": f"Lab = {coeffs[0]:.4f}*S + {coeffs[1]:.4f}*M + {coeffs[2]:.4f}*S*M + {coeffs[3]:.4f}"}


# ═══════════════════════════════════════════════════════════════
# C HEADER GENERATION
# ═══════════════════════════════════════════════════════════════

def c_func_name(model_idx, nut, version):
    ver = "r" if version == "raw" else "i"
    return f"model{model_idx}{ver}_{nut}"


def generate_c_header(results):
    """Generate v3/coefficients.h with all 30 inline functions."""
    lines = [
        "// Auto-generated by v3/calibrate.py",
        "// 5 models × 2 data versions (raw/interpolated) × 3 nutrients (N/P/K)",
        "// Usage: call modelX_Y(sensor_value, moisture_percent)",
        "//   - sensor_value in mg/kg (from NPK sensor)",
        "//   - moisture_percent 0-100 (from moisture sensor)",
        "// Returns: predicted lab-equivalent value in mg/kg",
        "",
        "#ifndef NPK_V3_CALIBRATION_H",
        "#define NPK_V3_CALIBRATION_H",
        "",
        "#include <math.h>",
        "",
    ]

    # Global k values
    lines.append("// Global Michaelis-Menten half-saturation constants (used by Model 3)")
    for nut in NUTRIENTS:
        lines.append(f"#define NPK_V3_K_{nut}  {results['global_k'][nut]:.2f}f")
    lines.append("")

    nut_labels = {"N": "Nitrogen", "P": "Phosphorus", "K": "Potassium"}
    model_names = {
        1: "Simple Linear: Lab = a*Sensor + b",
        2: "Linear + Moisture: Lab = a*Sensor + b*Moisture + c",
        3: "MM-Corrected Linear: corrected = Sensor*(M+K)/M, Lab = a*corrected + b",
        4: "Power Law: Lab = a * Sensor^b",
        5: "Interaction: Lab = a*S + b*M + c*S*M + d",
    }

    for mi in range(1, 6):
        lines.append(f"// ── Model {mi}: {model_names[mi]} ──")
        for nut in NUTRIENTS:
            for ver in ["raw", "interpolated"]:
                fn = c_func_name(mi, nut, ver)
                coef = results["models"][nut][f"model{mi}"][ver]
                if mi == 1:
                    body = f"return {coef['a']:.6f}f * sensor + {coef['b']:.6f}f;"
                    sig = "float sensor"
                elif mi == 2:
                    body = f"return {coef['a']:.6f}f * sensor + {coef['b']:.6f}f * moisture + {coef['c']:.6f}f;"
                    sig = "float sensor, float moisture"
                elif mi == 3:
                    body = (f"float corr = sensor * (moisture + NPK_V3_K_{nut}) / (moisture < 1.0f ? 1.0f : moisture); "
                            f"return {coef['a']:.6f}f * corr + {coef['b']:.6f}f;")
                    sig = "float sensor, float moisture"
                elif mi == 4:
                    body = f"return {coef['a']:.6f}f * powf(sensor < 0.1f ? 0.1f : sensor, {coef['b']:.6f}f);"
                    sig = "float sensor"
                elif mi == 5:
                    body = f"return {coef['a']:.6f}f*sensor + {coef['b']:.6f}f*moisture + {coef['c']:.6f}f*sensor*moisture + {coef['d']:.6f}f;"
                    sig = "float sensor, float moisture"

                ver_label = "raw" if ver == "raw" else "interp"
                comment = f"// [{nut}] [{ver_label}] {coef['eqn']}"
                lines.append(comment)
                lines.append(f"static inline float {fn}({sig}) {{")
                lines.append(f"    {body}")
                lines.append("}")
                lines.append("")
        lines.append("")

    lines.append("#endif // NPK_V3_CALIBRATION_H")
    return "\n".join(lines)


# ═══════════════════════════════════════════════════════════════
# PLOTTING
# ═══════════════════════════════════════════════════════════════

def plot_interpolation(sample, nut, orig_moist, orig_vals, interp_moist, interp_vals):
    """Original data points + PCHIP curve overlay for one sample+nutrient."""
    color = COLORS[nut]
    out_png = os.path.join(PLOTS_DIR, f"{sample}_{nut}.png")

    with tempfile.TemporaryDirectory() as tmp:
        orig_dat = os.path.join(tmp, "orig.dat")
        interp_dat = os.path.join(tmp, "interp.dat")
        labels_dat = os.path.join(tmp, "labels.dat")

        with open(orig_dat, "w") as f:
            for x, y in zip(orig_moist, orig_vals):
                f.write(f"{x}\t{y}\n")
        with open(interp_dat, "w") as f:
            for x, y in zip(interp_moist, interp_vals):
                f.write(f"{x}\t{y}\n")
        with open(labels_dat, "w") as f:
            for x, y in zip(orig_moist, orig_vals):
                f.write(f"{x}\t{y}\t{y:.0f}\n")

        gp_script = os.path.join(tmp, "plot.gp")
        gp_lines = [
            'set terminal pngcairo size 1200,800 enhanced font "Sans,12"',
            f'set output "{out_png}"',
            f'set title "{sample} — {nut}: Sensor vs Interpolated" font "Sans,14"',
            'set xlabel "Moisture (%)" font "Sans,12"',
            f'set ylabel "{Y_LABELS[nut]}" font "Sans,12"',
            'set grid lt 1 lc rgb "#e0e0e0"',
            'set xrange [-2:102]',
            f'plot "{interp_dat}" using 1:2 with lines lc rgb "{color}" lw 2 '
            f'title "PCHIP ({sample})", '
            f'"" using 1:2 with points pt 7 ps 0.8 lc rgb "{color}" notitle, '
            f'"{orig_dat}" using 1:2 with lines lc rgb "#000000" lw 1 dt 2 '
            f'title "Original connect", '
            f'"{orig_dat}" using 1:2 with points pt 7 ps 2 lc rgb "{color}" '
            f'title "Original ({sample})", '
            f'"{labels_dat}" using 1:($2+1.0):3 with labels font "Sans,9" '
            f'textcolor rgb "#333333" notitle',
        ]
        with open(gp_script, "w") as f:
            f.write("\n".join(gp_lines))
        subprocess.run(["gnuplot", gp_script], check=True, capture_output=True)
    return out_png


# ═══════════════════════════════════════════════════════════════
# MAIN
# ═══════════════════════════════════════════════════════════════

def main():
    # 1. Load data
    sensor_data = load_sensor_data()
    lab_data = load_lab_data()
    n_readings = sum(len(v) for v in sensor_data.values())
    print(f"Loaded {n_readings} sensor readings across {len(sensor_data)} samples")
    print(f"Loaded {len(lab_data)} lab treatments")
    print(f"Paired: {len(SAMPLES)} samples\n")

    # 2. Interpolate and save CSVs
    interp_data = {}
    print("Interpolating samples (PCHIP)...")
    for sample in SAMPLES:
        readings = sensor_data[sample]
        moisture, N_interp = interpolate_sample(readings, "N")
        _, P_interp = interpolate_sample(readings, "P")
        _, K_interp = interpolate_sample(readings, "K")
        interp_data[sample] = {"moisture": moisture, "N": N_interp, "P": P_interp, "K": K_interp}

        csv_path = os.path.join(INTERP_DIR, f"{sample}_interpolated.csv")
        with open(csv_path, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["Moisture (%)", "N (mg/kg)", "P (mg/kg)", "K (mg/kg)"])
            for i in range(len(moisture)):
                w.writerow([f"{moisture[i]:.0f}", f"{N_interp[i]:.2f}", f"{P_interp[i]:.2f}", f"{K_interp[i]:.2f}"])
        print(f"  {sample}: {len(readings)} readings → {csv_path}")

    # 3. Build datasets
    raw_dataset = build_raw_dataset(sensor_data, lab_data)
    interp_dataset = build_interp_dataset(interp_data, lab_data)
    print(f"\nRaw dataset: {len(raw_dataset)} points")
    print(f"Interpolated dataset: {len(interp_dataset)} points")

    # 4. Fit models
    results = {"global_k": {}, "models": {}}
    datasets = {"raw": raw_dataset, "interpolated": interp_dataset}

    print("\nFitting models...")
    for nut in NUTRIENTS:
        sen_col = f"{nut}_sen"
        lab_col = f"{nut}_lab"
        results["models"][nut] = {}

        # Fit global k for Model 3
        k_global = fit_global_k(raw_dataset, nut)
        results["global_k"][nut] = k_global
        print(f"\n  [{nut}] Global k = {k_global:.1f}")

        for ver, dataset in datasets.items():
            X_sen = np.array([r[sen_col] for r in dataset])
            X_moist = np.array([r["moisture"] for r in dataset])
            y = np.array([r[lab_col] for r in dataset])

            results["models"][nut][f"model1"] = results["models"][nut].get("model1", {})
            results["models"][nut][f"model2"] = results["models"][nut].get("model2", {})
            results["models"][nut][f"model3"] = results["models"][nut].get("model3", {})
            results["models"][nut][f"model4"] = results["models"][nut].get("model4", {})
            results["models"][nut][f"model5"] = results["models"][nut].get("model5", {})

            m1 = fit_model1(X_sen, y)
            m2 = fit_model2(X_sen, X_moist, y)
            m3 = fit_model3(X_sen, X_moist, y, k_global)
            m4 = fit_model4(X_sen, y)
            m5 = fit_model5(X_sen, X_moist, y)

            results["models"][nut]["model1"][ver] = m1
            results["models"][nut]["model2"][ver] = m2
            results["models"][nut]["model3"][ver] = m3
            results["models"][nut]["model4"][ver] = m4
            results["models"][nut]["model5"][ver] = m5

            print(f"    [{ver}] M1: {m1['eqn']}")
            print(f"    [{ver}] M2: {m2['eqn']}")
            print(f"    [{ver}] M3: {m3['eqn']}")
            print(f"    [{ver}] M4: {m4['eqn']}")
            print(f"    [{ver}] M5: {m5['eqn']}")

    # 5. Save JSON
    json_path = os.path.join(THIS_DIR, "coefficients.json")
    # Convert numpy types for JSON
    def clean(obj):
        if isinstance(obj, dict):
            return {k: clean(v) for k, v in obj.items()}
        elif isinstance(obj, (np.floating, np.integer)):
            return float(obj)
        return obj

    json_out = {
        "description": "v3 calibration — linear equations for ESP32 deployment",
        "data_source": "org_data/npk_sensor_data2.csv",
        "samples": SAMPLES,
        "paired_lab_treatments": [MAPPING[s] for s in SAMPLES],
        "unit_conversions": "Lab kg/ha → mg/kg (÷ 2.24). P→P2O5 ×2.29, K→K2O ×1.20",
        "global_k": {nut: float(v) for nut, v in results["global_k"].items()},
        "models": clean(results["models"]),
    }
    with open(json_path, "w") as f:
        json.dump(json_out, f, indent=2)
    print(f"\nSaved: {json_path}")

    # 6. Generate C header
    h_path = os.path.join(THIS_DIR, "coefficients.h")
    h_content = generate_c_header(results)
    with open(h_path, "w") as f:
        f.write(h_content)
    print(f"Saved: {h_path}")

    # 7. Generate plots
    print(f"\nGenerating interpolation plots ({len(SAMPLES)} samples × 3 nutrients)...")
    total = len(SAMPLES) * len(NUTRIENTS)
    count = 0
    for sample in SAMPLES:
        for nut in NUTRIENTS:
            readings = sensor_data[sample]
            orig_m = [r["moisture"] for r in readings]
            orig_v = [r[nut] for r in readings]
            interp_m = interp_data[sample]["moisture"]
            interp_v = interp_data[sample][nut]
            plot_interpolation(sample, nut, orig_m, orig_v, interp_m, interp_v)
            count += 1
            if count % 10 == 0:
                print(f"  {count}/{total} plots generated")

    print(f"\nDone. All outputs in v3/")
    print(f"  - {json_path}")
    print(f"  - {h_path}")
    print(f"  - {INTERP_DIR}/ (10 CSVs)")
    print(f"  - {PLOTS_DIR}/ (30 PNGs)")


if __name__ == "__main__":
    main()
