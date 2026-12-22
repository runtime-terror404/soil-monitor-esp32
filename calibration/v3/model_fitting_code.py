"""
Code snippets: Least Squares Regression for NPK Sensor Models
These are the exact methods used to fit Model 1, 2, and 3.
Run: python3 v3/model_fitting_code.py
"""

import csv, os
import numpy as np

# ── Load data ────────────────────────────────────────────────
SAMPLES = ["S-5","S-6","S-8","S-9","S-12","S-13","S-14","S-15","S-18","S-21"]
MAPPING = {f"S-{n}": f"T{n}" for n in [5,6,8,9,12,13,14,15,18,21]}
KGS = 2.24  # kg/ha to mg/kg
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Load lab data
lab = {}
with open(os.path.join(ROOT, "org_data", "soil_treatment_lab_data.csv")) as f:
    for r in csv.DictReader(f):
        lab[r["Treatment"]] = {
            "N":  float(r["N kg/ha"]) / KGS,
            "P":  float(r["P2O5 kg/ha"]) / KGS,
            "K":  float(r["K2O kg/ha"]) / KGS,
        }

# Load sensor data
rows = []
with open(os.path.join(ROOT, "org_data", "npk_sensor_data2.csv")) as f:
    for r in csv.DictReader(f):
        s = r["Sample Name"]
        if s in SAMPLES:
            t = MAPPING[s]
            rows.append({
                "moisture": float(r["Moisture (%)"]),
                "N_sen":    float(r["N (mg/kg)"]),
                "P_sen":    float(r["P (mg/kg)"]),
                "K_sen":    float(r["K (mg/kg)"]),
                "N_lab":    lab[t]["N"],
                "P_lab":    lab[t]["P"],
                "K_lab":    lab[t]["K"],
            })

print(f"Loaded {len(rows)} data points from {len(SAMPLES)} samples")

# ═══════════════════════════════════════════════════════════════
# MODEL 1: Simple Linear Regression
#   Lab = a * Sensor + b
#
# Least squares solution:
#   a = (n*Sum(x*y) - Sum(x)*Sum(y)) / (n*Sum(x^2) - Sum(x)^2)
#   b = (Sum(y) - a*Sum(x)) / n
# ═══════════════════════════════════════════════════════════════

def fit_model1(x, y):
    """Fit y = a*x + b using least squares. Returns (a, b)."""
    n = len(x)
    sum_x  = np.sum(x)
    sum_y  = np.sum(y)
    sum_xy = np.sum(x * y)
    sum_x2 = np.sum(x * x)

    a = (n * sum_xy - sum_x * sum_y) / (n * sum_x2 - sum_x * sum_x)
    b = (sum_y - a * sum_x) / n
    return a, b

# ── Fit for all 3 nutrients ─────────────────────────────────
for nut in ["N", "P", "K"]:
    x = np.array([r[f"{nut}_sen"] for r in rows])
    y = np.array([r[f"{nut}_lab"] for r in rows])
    a, b = fit_model1(x, y)
    print(f"\nModel 1 [{nut}]: Lab = {a:.4f} * Sensor + {b:.4f}")


# ═══════════════════════════════════════════════════════════════
# MODEL 2: Linear Regression with Moisture
#   Lab = a * Sensor + b * Moisture + c
#
# Matrix form:  X * beta = y
#   X = [sensor_1, moisture_1, 1]
#       [sensor_2, moisture_2, 1]
#       ...
#   beta = [a, b, c]^T
#
# Normal equation:  X^T * X * beta = X^T * y
# Solution:  beta = (X^T * X)^(-1) * (X^T * y)
# ═══════════════════════════════════════════════════════════════

def fit_model2(x1, x2, y):
    """Fit y = a*x1 + b*x2 + c using least squares. Returns (a, b, c)."""
    n = len(x1)
    # Build matrix X = [x1, x2, 1]
    X = np.column_stack([x1, x2, np.ones(n)])
    # Normal equation: beta = (X^T * X)^-1 * X^T * y
    beta = np.linalg.solve(X.T @ X, X.T @ y)
    return beta[0], beta[1], beta[2]

# ── Fit for all 3 nutrients ─────────────────────────────────
for nut in ["N", "P", "K"]:
    x1 = np.array([r[f"{nut}_sen"] for r in rows])
    x2 = np.array([r["moisture"] for r in rows])
    y  = np.array([r[f"{nut}_lab"] for r in rows])
    a, b, c = fit_model2(x1, x2, y)
    print(f"\nModel 2 [{nut}]: Lab = {a:.4f}*Sensor + {b:.4f}*Moisture + {c:.4f}")


# ═══════════════════════════════════════════════════════════════
# MODEL 3: Power Law Regression
#   Lab = a * Sensor^b
#
# Log transform:  log(Lab) = log(a) + b * log(Sensor)
# Let Y = log(Lab), X = log(Sensor), A = log(a)
# Then:  Y = A + b*X   (now a simple line)
# Fit with Model 1 least squares on (log_X, log_Y)
# Then:  a = exp(A)
# ═══════════════════════════════════════════════════════════════

def fit_model3(x, y):
    """Fit y = a * x^b using log-transform least squares. Returns (a, b)."""
    # Clamp zeros for log
    x_safe = np.maximum(x, 0.1)
    y_safe = np.maximum(y, 0.1)

    log_x = np.log(x_safe)
    log_y = np.log(y_safe)

    # Fit line: log_y = b * log_x + log_a
    b, log_a = fit_model1(log_x, log_y)
    a = np.exp(log_a)
    return a, b

# ── Fit for all 3 nutrients ─────────────────────────────────
for nut in ["N", "P", "K"]:
    x = np.array([r[f"{nut}_sen"] for r in rows])
    y = np.array([r[f"{nut}_lab"] for r in rows])
    a, b = fit_model3(x, y)
    print(f"\nModel 3 [{nut}]: Lab = {a:.4f} * Sensor^({b:.4f})")


# ═══════════════════════════════════════════════════════════════
# EXAMPLE: Manual calculation for Model 1 (Nitrogen)
# Shows every step so you can verify by hand
# ═══════════════════════════════════════════════════════════════

print("\n" + "="*60)
print("MANUAL CALCULATION WALKTHROUGH — Model 1 Nitrogen")
print("="*60)

x = np.array([r["N_sen"] for r in rows])
y = np.array([r["N_lab"] for r in rows])
n = len(x)

sum_x  = np.sum(x)
sum_y  = np.sum(y)
sum_xy = np.sum(x * y)
sum_x2 = np.sum(x * x)

print(f"n = {n}")
print(f"Sum(x)   = {sum_x:.2f}")
print(f"Sum(y)   = {sum_y:.2f}")
print(f"Sum(x*y) = {sum_xy:.2f}")
print(f"Sum(x^2) = {sum_x2:.2f}")
print()

# Numerator for a
num_a = n * sum_xy - sum_x * sum_y
print(f"a numerator = n*Sum(xy) - Sum(x)*Sum(y)")
print(f"            = {n}*{sum_xy:.2f} - {sum_x:.2f}*{sum_y:.2f}")
print(f"            = {num_a:.2f}")

# Denominator for a
den_a = n * sum_x2 - sum_x * sum_x
print(f"a denominator = n*Sum(x^2) - Sum(x)^2")
print(f"              = {n}*{sum_x2:.2f} - ({sum_x:.2f})^2")
print(f"              = {den_a:.2f}")

a = num_a / den_a
print(f"a = {num_a:.2f} / {den_a:.2f} = {a:.6f}")

# b
b = (sum_y - a * sum_x) / n
print(f"b = (Sum(y) - a*Sum(x)) / n")
print(f"  = ({sum_y:.2f} - {a:.4f}*{sum_x:.2f}) / {n}")
print(f"  = {b:.6f}")

print(f"\nFinal equation: Lab_N = {a:.4f} * Sensor_N + {b:.4f}")
