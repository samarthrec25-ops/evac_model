import joblib
import numpy as np
import pandas as pd

bundle = joblib.load("evac_tinyml/2_train/model.pkl")
model = bundle["model"]
features = bundle["features"]
LABELS = {0: "NORMAL", 1: "PRE_WARNING", 2: "EMERGENCY", 3: "FAULT"}

# 1. Edge-case test bench (hand-picked tricky scenarios)
edge_cases = [
    ("Clean room baseline",            [210, 27.5, 0, 0, 0,   0.0,  0.0], 0),
    ("Slightly warm, no smoke",        [240, 33.0, 0, 0, 0,   2.0,  0.5], 0),
    ("Mild smoke, flat temp (dust?)",  [360, 28.0, 0, 0, 0,   8.0,  0.1], 1),
    ("Fast smoke + temp ramp",         [490, 39.5, 0, 0, 0,  48.0,  2.3], 1),
    ("Borderline warning/emergency",   [595, 48.0, 0, 0, 0,  75.0,  3.5], 1),
    ("Smoke high + temp high",         [750, 55.0, 0, 0, 0,  95.0,  4.8], 2),
    ("Flame detected, low smoke",      [300, 32.0, 1, 0, 0,  15.0,  1.0], 2),
    ("Manual Call Point pressed",      [215, 27.5, 0, 0, 1,   0.0,  0.0], 2),
    ("Full fire (all high)",           [950, 68.0, 1, 1, 0, 140.0,  6.5], 2),
    ("Smoke wire unplugged (ADC=0)",   [0,   27.5, 0, 0, 0,   0.0,  0.0], 3),
    ("Smoke wire shorted (ADC=4095)",  [4095,28.0, 0, 0, 0,   0.0,  0.0], 3),
    ("Temp sensor fault (-10 C)",      [210, -10.0,0, 0, 0,   0.0,  0.0], 3),
]

print("=== EDGE CASE TESTS ===")
df_edge = pd.DataFrame([c[1] for c in edge_cases], columns=features)
preds = model.predict(df_edge)

passed = 0
for (name, vals, expected), pred in zip(edge_cases, preds):
    ok = (pred == expected)
    passed += int(ok)
    status = "PASS" if ok else "FAIL"
    print(f"[{status}] {name:<32} -> Pred: {LABELS[int(pred)]:<11} (Expected: {LABELS[expected]})")

print(f"\nEdge Cases Passed: {passed}/{len(edge_cases)}")

# 2. Quick 1,000-row noisy batch test
np.random.seed(99)
batch = pd.DataFrame({
    "smoke":  np.random.uniform(150, 1000, 1000),
    "temp":   np.random.uniform(24, 70, 1000),
    "flame":  np.random.choice([0, 1], 1000, p=[0.85, 0.15]),
    "vib":    np.random.choice([0, 1], 1000, p=[0.90, 0.10]),
    "mcp":    np.random.choice([0, 1], 1000, p=[0.95, 0.05]),
    "dSmoke": np.random.uniform(-5, 150, 1000),
    "dTemp":  np.random.uniform(-1, 7, 1000),
})
batch_preds = pd.Series(model.predict(batch)).map(LABELS).value_counts()
print("\n=== 1,000-ROW RANDOM STRESS TEST DISTRIBUTION ===")
print(batch_preds.to_string())