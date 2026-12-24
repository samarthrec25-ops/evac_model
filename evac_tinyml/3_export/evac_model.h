#ifndef EVAC_MODEL_H
#define EVAC_MODEL_H

// 0 = NORMAL, 1 = PRE_WARNING, 2 = EMERGENCY, 3 = FAULT
static inline int evac_predict(float smoke, float temp, float flame, float vib, float mcp, float dSmoke, float dTemp) {
    if (dSmoke <= 13.35f) {
        if (smoke <= 2548.50f) {
            if (smoke <= 71.50f) {
                return 3;
            } else {
                if (temp <= 34.10f) {
                    return 0;
                } else {
                    return 1;
                }
            }
        } else {
            return 3;
        }
    } else {
        if (smoke <= 599.00f) {
            if (smoke <= 282.00f) {
                return 0;
            } else {
                return 1;
            }
        } else {
            if (temp <= 39.15f) {
                if (dSmoke <= 61.00f) {
                    return 1;
                } else {
                    return 2;
                }
            } else {
                if (temp <= 41.15f) {
                    return 2;
                } else {
                    return 2;
                }
            }
        }
    }
}

#endif // EVAC_MODEL_H
