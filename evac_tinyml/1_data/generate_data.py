import numpy as np
import pandas as pd

np.random.seed(42)
N_PER_CLASS = 500
rows = []

# 0: NORMAL
for _ in range(N_PER_CLASS):
    rows.append([
        int(np.clip(np.random.normal(210, 25), 100, 350)),   # smoke ADC
        round(np.random.normal(27.5, 1.5), 1),             # temp C
        0, 0, 0,                                           # flame, vib, mcp
        round(np.random.normal(0, 5), 1),                  # dSmoke (slope)
        round(np.random.normal(0, 0.3), 2),                # dTemp (slope)
        0                                                  # label: NORMAL
    ])

# 1: PRE_WARNING (rising trend before hard threshold)
for _ in range(N_PER_CLASS):
    rows.append([
        int(np.clip(np.random.normal(480, 60), 340, 650)),
        round(np.random.normal(38.0, 3.0), 1),
        0,
        int(np.random.rand() < 0.15),
        0,
        round(np.random.normal(45, 15), 1),
        round(np.random.normal(2.2, 0.7), 2),
        1                                                  # label: PRE_WARNING
    ])

# 2: EMERGENCY (multi-sensor spike, flame, or MCP)
for _ in range(N_PER_CLASS):
    mcp = int(np.random.rand() < 0.2)
    flame = int(np.random.rand() < 0.6) if not mcp else 0
    rows.append([
        int(np.clip(np.random.normal(850, 140), 600, 3800)),
        round(np.random.normal(58.0, 8.0), 1),
        flame,
        int(np.random.rand() < 0.35),
        mcp,
        round(np.random.normal(120, 40), 1),
        round(np.random.normal(5.5, 1.8), 2),
        2                                                  # label: EMERGENCY
    ])

# 3: FAULT (disconnected wire -> 0 or saturated 4095)
for _ in range(N_PER_CLASS):
    smoke = int(np.random.choice([0, 4095]))
    temp = round(np.random.choice([-10.0, 150.0, 27.5]), 1)
    rows.append([smoke, temp, 0, 0, 0, 0.0, 0.0, 3])       # label: FAULT

cols = ["smoke", "temp", "flame", "vib", "mcp", "dSmoke", "dTemp", "label"]
df = pd.DataFrame(rows, columns=cols).sample(frac=1, random_state=42).reset_index(drop=True)
df.to_csv("evac_tinyml/1_data/sensor_data.csv", index=False)
print(f"Saved {len(df)} rows to evac_tinyml/1_data/sensor_data.csv")