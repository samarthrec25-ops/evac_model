import joblib
import pandas as pd
from sklearn.metrics import accuracy_score, classification_report, confusion_matrix
from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier

df = pd.read_csv("evac_tinyml/1_data/sensor_data.csv")
features = ["smoke", "temp", "flame", "vib", "mcp", "dSmoke", "dTemp"]
X = df[features]
y = df["label"]

X_train, X_test, y_train, y_test = train_test_split(
    X, y, test_size=0.2, random_state=42, stratify=y
)

model = DecisionTreeClassifier(max_depth=4, random_state=42)
model.fit(X_train, y_train)

preds = model.predict(X_test)
print(f"Test Accuracy: {accuracy_score(y_test, preds):.4f}")
print("\nConfusion Matrix:\n", confusion_matrix(y_test, preds))
print("\nReport:\n", classification_report(
    y_test, preds, target_names=["NORMAL", "PRE_WARNING", "EMERGENCY", "FAULT"]
))

joblib.dump({"model": model, "features": features}, "evac_tinyml/2_train/model.pkl")
print("Saved evac_tinyml/2_train/model.pkl")