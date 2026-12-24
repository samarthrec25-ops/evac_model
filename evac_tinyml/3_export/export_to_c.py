import joblib
import numpy as np
from sklearn.tree import _tree

bundle = joblib.load("evac_tinyml/2_train/model.pkl")
tree = bundle["model"].tree_
features = bundle["features"]

def recurse(node, depth):
    indent = "    " * depth
    if tree.feature[node] != _tree.TREE_UNDEFINED:
        name = features[tree.feature[node]]
        thresh = tree.threshold[node]
        return (
            f"{indent}if ({name} <= {thresh:.2f}f) {{\n"
            f"{recurse(tree.children_left[node], depth + 1)}"
            f"{indent}}} else {{\n"
            f"{recurse(tree.children_right[node], depth + 1)}"
            f"{indent}}}\n"
        )
    cls = int(np.argmax(tree.value[node][0]))
    return f"{indent}return {cls};\n"

header = (
    "#ifndef EVAC_MODEL_H\n"
    "#define EVAC_MODEL_H\n\n"
    "// 0 = NORMAL, 1 = PRE_WARNING, 2 = EMERGENCY, 3 = FAULT\n"
    "static inline int evac_predict(float smoke, float temp, float flame, "
    "float vib, float mcp, float dSmoke, float dTemp) {\n"
    + recurse(0, 1)
    + "}\n\n#endif // EVAC_MODEL_H\n"
)

with open("evac_tinyml/3_export/evac_model.h", "w") as f:
    f.write(header)

print("Exported evac_tinyml/3_export/evac_model.h")