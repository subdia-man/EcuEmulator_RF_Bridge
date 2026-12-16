import os
import json
import numpy as np

# ============================================================================
# 9 КЛАССОВ ДИАГНОСТИКИ (индексы 0..8)
# ============================================================================
CLASS_NAMES = [
    "Normal (Исправный двигатель)",
    "Misfire / Spark Plug (Пропуски зажигания / свеча)",
    "Vacuum Leak (Подсос воздуха / бедная смесь)",
    "Rich Mixture / Injector (Перелив / негерметичность форсунки)",
    "MAF Sensor Fault (Неисправность ДМРВ)",
    "Catalyst Degradation (Снижение эффективности катализатора)",
    "O2 Sensor B1S1 Fault (Неисправность 1-го лямбда-зонда)",
    "Cooling / Thermostat Fault (Перегрев / термостат)",
    "Low Fuel Pressure (Падение давления топлива)"
]

# ============================================================================
# 17 ВХОДНЫХ ПРИЗНАКОВ (вычисляются из скользящего окна 8 замеров = 2 сек)
# ============================================================================
#  0: load_mean       (%)      PID 0x04 среднее
#  1: ect_mean        (°C)     PID 0x05 среднее
#  2: stft1_mean      (%)      PID 0x06 среднее
#  3: ltft1_mean      (%)      PID 0x07 среднее
#  4: fuel_press_mean (кПа)    PID 0x0A среднее
#  5: map_mean        (кПа)    PID 0x0B среднее
#  6: rpm_mean        (об/мин) PID 0x0C среднее
#  7: speed_mean      (км/ч)   PID 0x0D среднее
#  8: timing_mean     (°)      PID 0x0E среднее
#  9: iat_mean        (°C)     PID 0x0F среднее
# 10: maf_mean        (г/с)    PID 0x10 среднее
# 11: throttle_mean   (%)      PID 0x11 среднее
# 12: rpm_ripple      (об/мин) Размах пульсаций (max - min) PID 0x0C в окне
# 13: load_ripple     (%)      Размах пульсаций (max - min) PID 0x04 в окне
# 14: map_ripple      (кПа)    Размах пульсаций (max - min) PID 0x0B в окне
# 15: s06_misfire_max (cnt)    Макс. счётчик пропусков Service 06 (MID 0xA2..A5)
# 16: s06_cat_ratio   (0..1)   Отношение val/max катализатора Service 06 (MID 0x21)

FEATURE_NAMES = [
    "load_mean", "ect_mean", "stft1_mean", "ltft1_mean", "fuel_press_mean",
    "map_mean", "rpm_mean", "speed_mean", "timing_mean", "iat_mean",
    "maf_mean", "throttle_mean", "rpm_ripple", "load_ripple", "map_ripple",
    "s06_misfire_max", "s06_cat_ratio"
]


def generate_synthetic_dataset(samples_per_class=2000, seed=42):
    rng = np.random.default_rng(seed)
    X_list = []
    y_list = []

    for cls_id in range(len(CLASS_NAMES)):
        for _ in range(samples_per_class):
            # Базовый режим работы (70% холостой ход, 30% движение/частичная нагрузка)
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
                rpm = rng.uniform(1500, 3200)
                speed = rng.uniform(30, 90)
                load = rng.normal(45.0, 8.0)
                map_kpa = rng.normal(55.0, 10.0)
                maf = (rpm / 760.0) * rng.normal(3.1, 0.4)
                throttle = rng.normal(24.0, 5.0)
                timing = rng.normal(18.0, 4.0)

            ect = rng.normal(90.0, 4.0)
            iat = rng.normal(32.0, 6.0)
            stft1 = rng.normal(0.0, 2.2)
            ltft1 = rng.normal(0.5, 2.0)
            fuel_press = rng.normal(360.0, 10.0)

            rpm_ripple = rng.uniform(8.0, 25.0)
            load_ripple = rng.uniform(0.5, 2.0)
            map_ripple = rng.uniform(0.5, 2.0)
            s06_misfire = rng.integers(0, 3)
            s06_cat_ratio = rng.uniform(0.20, 0.55)

            # Моделируем физические симптомы каждой неисправности
            if cls_id == 1:  # Misfire / Spark Plug (Отказ свечи / пропуски)
                if is_idle:
                    rpm = rng.normal(740, 25)
                    load = rng.normal(38.0, 3.5)
                    map_kpa = rng.normal(48.0, 3.0)
                    throttle = rng.normal(16.5, 1.2)
                    timing = rng.normal(9.5, 2.0)
                rpm_ripple = rng.uniform(55.0, 140.0)
                load_ripple = rng.uniform(4.5, 11.0)
                map_ripple = rng.uniform(4.0, 9.0)
                stft1 = rng.normal(14.0, 4.5)
                ltft1 = rng.normal(10.0, 3.5)
                s06_misfire = rng.integers(18, 95)

            elif cls_id == 2:  # Vacuum Leak (Подсос неучтённого воздуха)
                if is_idle:
                    rpm = rng.normal(860, 45)
                    map_kpa = rng.normal(47.0, 4.0)
                    maf = rng.normal(1.8, 0.25)  # ДМРВ видит меньше воздуха, чем прошло мимо него
                    throttle = rng.normal(10.5, 1.0)
                stft1 = rng.normal(18.0, 4.0)
                ltft1 = rng.normal(16.5, 3.5)
                rpm_ripple = rng.uniform(22.0, 50.0)

            elif cls_id == 3:  # Rich Mixture / Leaking Injector (Перелив топлива)
                stft1 = rng.normal(-17.5, 4.0)
                ltft1 = rng.normal(-15.0, 3.5)
                if is_idle:
                    rpm = rng.normal(710, 25)
                    timing = rng.normal(3.5, 1.5)
                rpm_ripple = rng.uniform(18.0, 42.0)

            elif cls_id == 4:  # MAF Sensor Fault (Неисправность ДМРВ)
                # Расхождение между показаниями MAF и расчётным воздухом по MAP/RPM
                if rng.random() < 0.5:
                    maf = rng.uniform(0.2, 0.8)    # Заниженные показания / обрыв
                    stft1 = rng.normal(19.0, 4.0)
                    ltft1 = rng.normal(14.0, 3.5)
                else:
                    maf = maf * rng.uniform(1.6, 2.2)  # Завышенные показания
                    stft1 = rng.normal(-18.0, 4.0)
                    ltft1 = rng.normal(-13.0, 3.5)
                load = rng.normal(12.0 if maf < 1.0 else 72.0, 5.0)

            elif cls_id == 5:  # Catalyst Degradation (Деградация катализатора)
                # Топливные коррекции и работа ДВС почти в норме, но индекс старения в Service 06 > 0.85
                s06_cat_ratio = rng.uniform(0.86, 1.35)
                stft1 = rng.normal(1.5, 2.5)
                ltft1 = rng.normal(2.0, 2.5)

            elif cls_id == 6:  # O2 Sensor B1S1 Fault (Зависание / медленный отклик 1-го зонда)
                # Коррекции уплывают в упор из-за зависшего опорного напряжения (~0.45 В)
                stft1 = rng.choice([-22.0, 22.0]) + rng.normal(0.0, 2.5)
                ltft1 = rng.normal(0.0, 2.0)
                load_ripple = rng.uniform(0.3, 1.2)

            elif cls_id == 7:  # Cooling / Thermostat Fault (Перегрев или недогрев)
                if rng.random() < 0.7:
                    ect = rng.uniform(109.0, 126.0)  # Перегрев ДВС
                    timing = rng.normal(1.0, 1.5)    # ЭБУ откатывает УОЗ от детонации
                else:
                    ect = rng.uniform(52.0, 68.0)    # Заклинивший в открытом положении термостат
                    ltft1 = rng.normal(7.5, 2.0)

            elif cls_id == 8:  # Low Fuel Pressure (Падение давления в рампе)
                fuel_press = rng.uniform(160.0, 255.0)  # Норма ~360 кПа
                stft1 = rng.normal(18.5, 4.0)
                ltft1 = rng.normal(14.5, 3.5)
                if not is_idle:
                    rpm_ripple = rng.uniform(35.0, 80.0)

            features = [
                load, ect, stft1, ltft1, fuel_press,
                map_kpa, rpm, speed, timing, iat,
                maf, throttle, rpm_ripple, load_ripple, map_ripple,
                float(s06_misfire), s06_cat_ratio
            ]
            X_list.append(features)
            y_list.append(cls_id)

    X = np.array(X_list, dtype=np.float32)
    y = np.array(y_list, dtype=np.int64)
    return X, y


# ============================================================================
# ОБУЧЕНИЕ КОМПАКТНОЙ НЕЙРОСЕТИ (17 -> 32 ReLU -> 9 Softmax) НА ЧИСТОМ NUMPY
# ============================================================================
def train_mlp(X_train, y_train, X_val, y_val, hidden_dim=32, epochs=180, lr=0.005, batch_size=128):
    rng = np.random.default_rng(123)
    in_dim = X_train.shape[1]
    num_classes = len(CLASS_NAMES)

    # Инициализация весов He
    W1 = rng.normal(0, np.sqrt(2.0 / in_dim), (in_dim, hidden_dim)).astype(np.float32)
    b1 = np.zeros(hidden_dim, dtype=np.float32)
    W2 = rng.normal(0, np.sqrt(2.0 / hidden_dim), (hidden_dim, num_classes)).astype(np.float32)
    b2 = np.zeros(num_classes, dtype=np.float32)

    # Параметры Adam
    params = [W1, b1, W2, b2]
    m = [np.zeros_like(p) for p in params]
    v = [np.zeros_like(p) for p in params]
    t = 0

    n_samples = X_train.shape[0]
    y_onehot = np.eye(num_classes, dtype=np.float32)[y_train]

    for epoch in range(1, epochs + 1):
        perm = rng.permutation(n_samples)
        X_shuf = X_train[perm]
        Y_shuf = y_onehot[perm]

        for start in range(0, n_samples, batch_size):
            xb = X_shuf[start:start + batch_size]
            yb = Y_shuf[start:start + batch_size]
            bs = xb.shape[0]

            # Forward
            z1 = xb @ W1 + b1
            a1 = np.maximum(0.0, z1)
            logits = a1 @ W2 + b2
            logits -= np.max(logits, axis=1, keepdims=True)
            exp_l = np.exp(logits)
            probs = exp_l / np.sum(exp_l, axis=1, keepdims=True)

            # Backward
            dlogits = (probs - yb) / bs
            dW2 = a1.T @ dlogits
            db2 = np.sum(dlogits, axis=0)

            da1 = dlogits @ W2.T
            dz1 = da1 * (z1 > 0)
            dW1 = xb.T @ dz1
            db1 = np.sum(dz1, axis=0)

                        # Adam update
            t += 1
            grads = [dW1, db1, dW2, db2]
            for i in range(4):
                m[i] = 0.9 * m[i] + 0.1 * grads[i]
                v[i] = 0.999 * v[i] + 0.001 * (grads[i] ** 2)
                m_hat = m[i] / (1.0 - 0.9 ** t)
                v_hat = v[i] / (1.0 - 0.999 ** t)
                params[i] -= lr * m_hat / (np.sqrt(v_hat) + 1e-8)

        if epoch % 30 == 0 or epoch == epochs:
            val_preds = predict_mlp(X_val, W1, b1, W2, b2).argmax(axis=1)
            acc = np.mean(val_preds == y_val) * 100.0
            print(f"Epoch {epoch:3d}/{epochs} | Validation Accuracy: {acc:.2f}%")

    return W1, b1, W2, b2


def predict_mlp(X, W1, b1, W2, b2):
    a1 = np.maximum(0.0, X @ W1 + b1)
    logits = a1 @ W2 + b2
    logits -= np.max(logits, axis=1, keepdims=True)
    exp_l = np.exp(logits)
    return exp_l / np.sum(exp_l, axis=1, keepdims=True)


# ============================================================================
# ЭКСПОРТ ГОТОВОЙ МОДЕЛИ В C++ ЗАГОЛОВОК ДЛЯ ESP32-S3 (model_data.h)
# ============================================================================
def export_cpp_header(filepath, mean, std, W1, b1, W2, b2):
    in_dim, hid_dim = W1.shape
    out_dim = W2.shape[1]

    def fmt_arr(arr):
        flat = arr.flatten()
        return ", ".join(f"{val:.6f}f" for val in flat)

    code = f"""#pragma once
// Сгенерировано автоматически скриптом ml_trainer/train_diag_model.py
// Архитектура TinyML MLP: {in_dim} признаков -> {hid_dim} ReLU -> {out_dim} классов Softmax

#include <cmath>
#include <cstdint>

namespace TinyDiagModel {{

constexpr int INPUT_DIM   = {in_dim};
constexpr int HIDDEN_DIM  = {hid_dim};
constexpr int NUM_CLASSES = {out_dim};

static const char* const CLASS_LABELS[NUM_CLASSES] = {{
    "Normal (Engine OK)",
    "Misfire / Spark Plug",
    "Vacuum Leak (Lean)",
    "Rich Mixture / Injector",
    "MAF Sensor Fault",
    "Catalyst Degradation",
    "O2 Sensor B1S1 Fault",
    "Cooling / Thermostat",
    "Low Fuel Pressure"
}};

static const float FEAT_MEAN[INPUT_DIM] = {{ {fmt_arr(mean)} }};
static const float FEAT_STD[INPUT_DIM]  = {{ {fmt_arr(std)} }};

static const float W1[INPUT_DIM * HIDDEN_DIM]   = {{ {fmt_arr(W1)} }};
static const float B1[HIDDEN_DIM]               = {{ {fmt_arr(b1)} }};
static const float W2[HIDDEN_DIM * NUM_CLASSES] = {{ {fmt_arr(W2)} }};
static const float B2[NUM_CLASSES]              = {{ {fmt_arr(b2)} }};

// Прямой проход нейросети на ESP32-S3 (< 0.1 мс)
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
        hidden[h] = (sum > 0.0f) ? sum : 0.0f; // ReLU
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
    print(f"\\n[OK] Модель сохранена в {filepath} ({os.path.getsize(filepath)} байт)")


if __name__ == "__main__":
    print("1. Генерация синтетического датасета OBD-II (9 классов)...")
    X, y = generate_synthetic_dataset(samples_per_class=2000)

    # Перемешиваем и делим 80% train / 20% validation
    rng = np.random.default_rng(77)
    idx = rng.permutation(len(X))
    X, y = X[idx], y[idx]

    split = int(0.8 * len(X))
    X_train, y_train = X[:split], y[:split]
    X_val, y_val = X[split:], y[split:]

    # Стандартизация (Z-score)
    mean = X_train.mean(axis=0)
    std = X_train.std(axis=0) + 1e-6

    X_train_norm = (X_train - mean) / std
    X_val_norm = (X_val - mean) / std

    print("2. Обучение компактной нейросети (17 -> 32 -> 9)...")
    W1, b1, W2, b2 = train_mlp(X_train_norm, y_train, X_val_norm, y_val, hidden_dim=32, epochs=180)

    # Контрольный тест на твоём профиле отказа свечи (P0301)
    spark_plug_sample = np.array([[
        39.0,   # load_mean (%)
        92.0,   # ect_mean (°C)
        17.2,   # stft1_mean (%)
        11.7,   # ltft1_mean (%)
        360.0,  # fuel_press_mean (кПа)
        48.5,   # map_mean (кПа)
        750.0,  # rpm_mean (об/мин)
        0.0,    # speed_mean (км/ч)
        9.0,    # timing_mean (°)
        34.0,   # iat_mean (°C)
        3.8,    # maf_mean (г/с)
        16.5,   # throttle_mean (%)
        80.0,   # rpm_ripple (об/мин)
        6.3,    # load_ripple (%)
        7.0,    # map_ripple (кПа)
        42.0,   # s06_misfire_max (cnt)
        0.85    # s06_cat_ratio
    ]], dtype=np.float32)

    probs = predict_mlp((spark_plug_sample - mean) / std, W1, b1, W2, b2)[0]
    pred_cls = int(np.argmax(probs))
    print(f"\n3. Проверка на профиле отказа свечи (P0301):")
    print(f"   Вердикт: {CLASS_NAMES[pred_cls]} — уверенность {probs[pred_cls]*100:.1f}%")

    # Экспорт готового C++ заголовка прямо в include/model_data.h проекта PlatformIO
    out_header = os.path.join(os.path.dirname(__file__), "..", "include", "model_data.h")
    export_cpp_header(out_header, mean, std, W1, b1, W2, b2)