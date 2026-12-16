import os
import numpy as np

CLASS_NAMES = [
    "Normal (Двигатель исправен)",
    "Misfire / Spark Plug (Пропуски зажигания / свеча)",
    "Vacuum Leak (Подсос воздуха / бедная смесь)",
    "Rich Mixture / Injector (Перелив / форсунка)",
    "MAF Sensor Fault (Неисправность ДМРВ)",
    "Catalyst Degradation (Деградация катализатора)",
    "O2 Sensor B1S1 Fault (Неисправность лямбда-зонда B1S1)",
    "Engine Overheat (Перегрев двигателя)",
    "Thermostat Stuck Open (Термостат открыт / недогрев)",
    "Low Fuel Pressure (Падение давления топлива)",
    "Knock Sensor Fault (Сбой датчика детонации / откат УОЗ)",
    "Clogged Air Filter (Забит воздушный фильтр)",
    "Clogged Exhaust / Cat (Противодавление выпуска)",
    "IAC / Throttle Sticking (Подклинивание РХХ / дросселя)",
    "MAP Sensor Fault (Неисправность ДАД / MAP)",
    "Brake Booster Leak (Утечка вакуума ВУТ)"
]

# 20 входных признаков
def generate_synthetic_dataset(samples_per_class=2000, seed=42):
    rng = np.random.default_rng(seed)
    X_list, y_list = [], []

    for cls_id in range(len(CLASS_NAMES)):
        for _ in range(samples_per_class):
            is_idle = rng.random() < 0.70

            if is_idle:
                rpm = rng.normal(760, 20)
                speed = 0.0
                load = rng.normal(24.0, 2.5)
                map_kpa = rng.normal(33.0, 2.0)
                maf = rng.normal(2.7, 0.3)
                throttle = rng.normal(12.5, 1.0)
                timing = rng.normal(6.5, 1.5)
            else:
                rpm = rng.uniform(1600, 3200)
                speed = rng.uniform(35, 90)
                load = rng.normal(45.0, 7.0)
                map_kpa = rng.normal(55.0, 9.0)
                maf = (rpm / 760.0) * rng.normal(3.1, 0.4)
                throttle = rng.normal(24.0, 4.5)
                timing = rng.normal(18.0, 3.5)

            ect = rng.normal(90.0, 3.5)
            iat = rng.normal(32.0, 5.5)
            stft1 = rng.normal(0.0, 2.0)
            ltft1 = rng.normal(0.5, 1.8)
            fuel_press = rng.normal(360.0, 9.0)

            rpm_ripple = rng.uniform(8.0, 24.0)
            load_ripple = rng.uniform(0.5, 1.8)
            map_ripple = rng.uniform(0.5, 1.8)
            thr_ripple = rng.uniform(0.1, 0.6)

            s06_misfire = float(rng.integers(0, 3))
            s06_cat_ratio = rng.uniform(0.20, 0.55)
            s05_o2_vmin = rng.uniform(0.08, 0.16)
            s05_o2_sw = rng.uniform(55.0, 95.0)

            if cls_id == 1:  # Misfire / Spark Plug
                if is_idle:
                    rpm = rng.normal(740, 25)
                    load = rng.normal(38.0, 3.5)
                    map_kpa = rng.normal(48.0, 3.0)
                    throttle = rng.normal(16.5, 1.2)
                    timing = rng.normal(9.5, 2.0)
                rpm_ripple = rng.uniform(60.0, 145.0)
                load_ripple = rng.uniform(4.5, 11.0)
                map_ripple = rng.uniform(4.0, 9.0)
                stft1 = rng.normal(14.5, 4.0)
                ltft1 = rng.normal(10.5, 3.0)
                s06_misfire = float(rng.integers(18, 95))
                s05_o2_vmin = rng.uniform(0.02, 0.07)

            elif cls_id == 2:  # Vacuum Leak (накопленный подсос)
                if is_idle:
                    rpm = rng.normal(860, 40)
                    map_kpa = rng.normal(47.0, 3.5)
                    maf = rng.normal(1.8, 0.25)
                    throttle = rng.normal(10.5, 1.0)
                stft1 = rng.normal(17.5, 3.5)
                ltft1 = rng.normal(16.5, 3.0)
                s05_o2_vmin = rng.uniform(0.03, 0.08)

            elif cls_id == 3:  # Rich Mixture / Injector
                stft1 = rng.normal(-17.5, 3.5)
                ltft1 = rng.normal(-15.5, 3.0)
                if is_idle:
                    rpm = rng.normal(710, 22)
                    timing = rng.normal(3.5, 1.5)
                s05_o2_vmin = rng.uniform(0.25, 0.45)

            elif cls_id == 4:  # MAF Sensor Fault
                if rng.random() < 0.5:
                    maf = rng.uniform(0.2, 0.75)
                    stft1 = rng.normal(19.0, 3.5)
                    ltft1 = rng.normal(14.0, 3.0)
                    load = rng.normal(11.0, 2.5)
                else:
                    maf = maf * rng.uniform(1.7, 2.3)
                    stft1 = rng.normal(-18.5, 3.5)
                    ltft1 = rng.normal(-13.5, 3.0)
                    load = rng.normal(74.0, 5.0)

            elif cls_id == 5:  # Catalyst Degradation
                s06_cat_ratio = rng.uniform(0.88, 1.35)
                stft1 = rng.normal(1.5, 2.2)
                ltft1 = rng.normal(2.0, 2.2)

            elif cls_id == 6:  # O2 Sensor B1S1 Fault
                stft1 = rng.choice([-22.0, 22.0]) + rng.normal(0.0, 2.2)
                ltft1 = rng.normal(0.0, 1.8)
                s05_o2_sw = rng.uniform(210.0, 480.0)
                s05_o2_vmin = rng.uniform(0.35, 0.50)

            elif cls_id == 7:  # Engine Overheat
                ect = rng.uniform(110.0, 128.0)
                timing = rng.normal(-1.0, 1.5)
                iat = rng.normal(48.0, 6.0)

            elif cls_id == 8:  # Thermostat Stuck Open
                ect = rng.uniform(50.0, 67.0)
                ltft1 = rng.normal(8.0, 2.0)
                stft1 = rng.normal(4.0, 2.0)

            elif cls_id == 9:  # Low Fuel Pressure
                fuel_press = rng.uniform(155.0, 250.0)
                stft1 = rng.normal(18.5, 3.5)
                ltft1 = rng.normal(14.5, 3.0)
                if not is_idle:
                    rpm_ripple = rng.uniform(35.0, 80.0)

            elif cls_id == 10:  # Knock Sensor Fault
                timing = rng.uniform(-7.0, -1.5)
                ect = rng.normal(91.0, 3.0)
                load = rng.normal(load + 5.0, 3.0)

            elif cls_id == 11:  # Clogged Air Filter
                throttle = rng.normal(throttle + 9.0, 2.0)
                map_kpa = rng.normal(map_kpa - 7.0, 2.0)
                maf = maf * rng.uniform(0.68, 0.80)
                ltft1 = rng.normal(-8.5, 2.5)

            elif cls_id == 12:  # Clogged Exhaust / Cat Backpressure
                map_kpa = rng.uniform(76.0, 94.0)
                if not is_idle:
                    rpm = rng.uniform(1800, 2400)
                    throttle = rng.uniform(42.0, 65.0)
                timing = rng.normal(2.0, 2.0)
                s06_cat_ratio = rng.uniform(0.75, 1.15)

            elif cls_id == 13:  # IAC / Throttle Sticking
                if is_idle:
                    rpm = rng.uniform(1100, 1550)
                    rpm_ripple = rng.uniform(90.0, 220.0)
                    thr_ripple = rng.uniform(2.5, 6.5)
                    throttle = rng.uniform(16.0, 24.0)

            elif cls_id == 14:  # MAP Sensor Fault
                map_kpa = rng.choice([rng.uniform(8.0, 14.0), rng.uniform(97.0, 105.0)])
                stft1 = rng.normal(0.5, 2.5)
                ltft1 = rng.normal(0.5, 2.5)

            elif cls_id == 15:  # Brake Booster Leak (свежая резкая утечка вакуума)
                if is_idle:
                    rpm = rng.normal(920, 35)
                    map_kpa = rng.normal(51.0, 3.5)
                stft1 = rng.uniform(20.0, 28.0)
                ltft1 = rng.normal(1.0, 1.5)  # LTFT ещё не успел адаптироваться!

            features = [
                load, ect, stft1, ltft1, fuel_press,
                map_kpa, rpm, speed, timing, iat,
                maf, throttle, rpm_ripple, load_ripple, map_ripple,
                thr_ripple, s06_misfire, s06_cat_ratio, s05_o2_vmin, s05_o2_sw
            ]
            X_list.append(features)
            y_list.append(cls_id)

    return np.array(X_list, dtype=np.float32), np.array(y_list, dtype=np.int64)

def predict_mlp(X, W1, b1, W2, b2):
    a1 = np.maximum(0.0, X @ W1 + b1)
    logits = a1 @ W2 + b2
    logits -= np.max(logits, axis=1, keepdims=True)
    exp_l = np.exp(logits)
    return exp_l / np.sum(exp_l, axis=1, keepdims=True)

def train_mlp(X_train, y_train, X_val, y_val, hidden_dim=48, epochs=210, lr=0.005, batch_size=128):
    rng = np.random.default_rng(123)
    in_dim = X_train.shape[1]
    num_classes = len(CLASS_NAMES)

    W1 = rng.normal(0, np.sqrt(2.0 / in_dim), (in_dim, hidden_dim)).astype(np.float32)
    b1 = np.zeros(hidden_dim, dtype=np.float32)
    W2 = rng.normal(0, np.sqrt(2.0 / hidden_dim), (hidden_dim, num_classes)).astype(np.float32)
    b2 = np.zeros(num_classes, dtype=np.float32)

    params = [W1, b1, W2, b2]
    m = [np.zeros_like(p) for p in params]
    v = [np.zeros_like(p) for p in params]
    t = 0

    n_samples = X_train.shape[0]
    y_onehot = np.eye(num_classes, dtype=np.float32)[y_train]

    for epoch in range(1, epochs + 1):
        perm = rng.permutation(n_samples)
        X_shuf, Y_shuf = X_train[perm], y_onehot[perm]

        for start in range(0, n_samples, batch_size):
            xb = X_shuf[start:start + batch_size]
            yb = Y_shuf[start:start + batch_size]
            bs = xb.shape[0]

            z1 = xb @ W1 + b1
            a1 = np.maximum(0.0, z1)
            logits = a1 @ W2 + b2
            logits -= np.max(logits, axis=1, keepdims=True)
            exp_l = np.exp(logits)
            probs = exp_l / np.sum(exp_l, axis=1, keepdims=True)

            dlogits = (probs - yb) / bs
            dW2 = a1.T @ dlogits
            db2 = np.sum(dlogits, axis=0)
            da1 = dlogits @ W2.T
            dz1 = da1 * (z1 > 0)
            dW1 = xb.T @ dz1
            db1 = np.sum(dz1, axis=0)

            t += 1
            grads = [dW1, db1, dW2, db2]
            for i in range(4):
                m[i] = 0.9 * m[i] + 0.1 * grads[i]
                v[i] = 0.999 * v[i] + 0.001 * (grads[i] ** 2)
                m_hat = m[i] / (1.0 - 0.9 ** t)
                v_hat = v[i] / (1.0 - 0.999 ** t)
                params[i] -= lr * m_hat / (np.sqrt(v_hat) + 1e-8)

        if epoch % 35 == 0 or epoch == epochs:
            val_preds = predict_mlp(X_val, W1, b1, W2, b2).argmax(axis=1)
            acc = np.mean(val_preds == y_val) * 100.0
            print(f"Epoch {epoch:3d}/{epochs} | Validation Accuracy: {acc:.2f}%")

    return W1, b1, W2, b2


def export_cpp_header(filepath, mean, std, W1, b1, W2, b2):
    in_dim, hid_dim = W1.shape
    out_dim = W2.shape[1]

    def fmt_arr(arr):
        return ", ".join(f"{val:.6f}f" for val in arr.flatten())

    code = f"""#pragma once
#include <cmath>
#include <cstdint>

namespace TinyDiagModel {{

constexpr int INPUT_DIM   = {in_dim};
constexpr int HIDDEN_DIM  = {hid_dim};
constexpr int NUM_CLASSES = {out_dim};

static const float FEAT_MEAN[INPUT_DIM] = {{ {fmt_arr(mean)} }};
static const float FEAT_STD[INPUT_DIM]  = {{ {fmt_arr(std)} }};

static const float W1[INPUT_DIM * HIDDEN_DIM]   = {{ {fmt_arr(W1)} }};
static const float B1[HIDDEN_DIM]               = {{ {fmt_arr(b1)} }};
static const float W2[HIDDEN_DIM * NUM_CLASSES] = {{ {fmt_arr(W2)} }};
static const float B2[NUM_CLASSES]              = {{ {fmt_arr(b2)} }};

inline int Predict(const float rawFeatures[INPUT_DIM], float outProbs[NUM_CLASSES]) {{
    float xNorm[INPUT_DIM];
    for (int i = 0; i < INPUT_DIM; ++i) {{
        float s = (FEAT_STD[i] > 1e-6f) ? FEAT_STD[i] : 1.0f;
        xNorm[i] = (rawFeatures[i] - FEAT_MEAN[i]) / s;
    }}

    float hidden[HIDDEN_DIM];
    for (int h = 0; h < HIDDEN_DIM; ++h) {{
        float sum = B1[h];
        for (int i = 0; i < INPUT_DIM; ++i) {{
            sum += xNorm[i] * W1[i * HIDDEN_DIM + h];
        }}
        hidden[h] = (sum > 0.0f) ? sum : 0.0f;
    }}

    float logits[NUM_CLASSES];
    float maxLogit = -1e30f;
    for (int c = 0; c < NUM_CLASSES; ++c) {{
        float sum = B2[c];
        for (int h = 0; h < HIDDEN_DIM; ++h) {{
            sum += hidden[h] * W2[h * NUM_CLASSES + c];
        }}
        logits[c] = sum;
        if (sum > maxLogit) maxLogit = sum;
    }}

    float expSum = 0.0f;
    for (int c = 0; c < NUM_CLASSES; ++c) {{
        outProbs[c] = expf(logits[c] - maxLogit);
        expSum += outProbs[c];
    }}

    int bestClass = 0;
    for (int c = 0; c < NUM_CLASSES; ++c) {{
        outProbs[c] /= expSum;
        if (outProbs[c] > outProbs[bestClass]) {{
            bestClass = c;
        }}
    }}
    return bestClass;
}}

}} // namespace TinyDiagModel
"""
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    with open(filepath, "w", encoding="utf-8") as f:
        f.write(code)
    print(f"\n[OK] Модель на {out_dim} классов сохранена в {filepath} ({os.path.getsize(filepath)} байт)")


if __name__ == "__main__":
    print("1. Генерация датасета OBD-II (16 классов, 32 000 примеров)...")
    X, y = generate_synthetic_dataset(samples_per_class=2000)

    rng = np.random.default_rng(77)
    idx = rng.permutation(len(X))
    X, y = X[idx], y[idx]

    split = int(0.8 * len(X))
    X_train, y_train = X[:split], y[:split]
    X_val, y_val = X[split:], y[split:]

    mean = X_train.mean(axis=0)
    std = X_train.std(axis=0) + 1e-6

    print("2. Обучение нейросети (20 -> 48 -> 16)...")
    W1, b1, W2, b2 = train_mlp((X_train - mean) / std, y_train, (X_val - mean) / std, y_val)

    out_header = os.path.join(os.path.dirname(__file__), "..", "include", "model_data.h")
    export_cpp_header(out_header, mean, std, W1, b1, W2, b2)
