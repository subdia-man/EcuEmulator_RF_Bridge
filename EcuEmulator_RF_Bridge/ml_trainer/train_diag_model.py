import os
import csv
import glob
import struct
import numpy as np

# ============================================================================
# 24 КЛАССА ДИАГНОСТИКИ ДВИГАТЕЛЯ (индексы 0..23)
# ============================================================================
CLASS_NAMES = [
    "Normal (Двигатель исправен)",
    "Misfire / Spark Plug (Пропуски зажигания / свеча)",
    "Ignition Coil / Wire Fault (Отказ катушки зажигания)",
    "Vacuum Leak (Подсос неучтённого воздуха)",
    "Brake Booster Leak (Утечка вакуума ВУТ тормозов)",
    "Rich Mixture / Leaking Injector (Перелив / течь форсунки)",
    "Clogged Fuel Injectors (Забитые форсунки под нагрузкой)",
    "Low Fuel Pressure (Падение давления в топливной рампе)",
    "Fuel Pressure Regulator / High Press (Завышенное давление топлива)",
    "MAF Sensor Underreading (ДМРВ занижает / загрязнён)",
    "MAF Sensor Overreading (ДМРВ завышает показания)",
    "MAP Sensor Fault (Неисправность ДАД / MAP-сенсора)",
    "TPS / Throttle Body Fault (Сбой ДПДЗ / дроссельной заслонки)",
    "IAC Valve Sticking (Подклинивание регулятора ХХ)",
    "O2 Sensor B1S1 Slow/Dead (Неисправность 1-го лямбда-зонда)",
    "O2 Sensor B1S2 Fault (Неисправность 2-го лямбда-зонда)",
    "Catalyst Degradation (Снижение эффективности катализатора)",
    "Clogged Exhaust / Cat Backpressure (Забит катализатор / выпуск)",
    "EGR Valve Stuck Open (Клапан EGR заклинил открытым)",
    "EGR Valve Stuck Closed (Клапан EGR заклинил закрытым)",
    "Engine Overheat / Fan Fault (Перегрев двигателя / вентилятор)",
    "Thermostat Stuck Open (Термостат заклинил открытым / недогрев)",
    "IAT Sensor Fault (Неисправность датчика температуры воздуха)",
    "Knock Sensor / Timing Retard (Сбой датчика детонации / УОЗ)"
]

def compute_derived_features(stft1, ltft1, maf, rpm, map_kpa, speed, throttle):
    total_ft = stft1 + ltft1
    denom = max(1000.0, rpm * map_kpa)
    air_ratio = (maf * 10000.0) / denom
    is_idle = 1.0 if (speed < 3.0 and throttle < 16.0) else 0.0
    return total_ft, air_ratio, is_idle

# 22 входных признака:
# 0:load, 1:ect, 2:stft1, 3:ltft1, 4:fuel_press, 5:map_kpa, 6:rpm, 7:speed,
# 8:timing, 9:iat, 10:maf, 11:throttle, 12:rpm_rip, 13:load_rip, 14:map_rip,
# 15:thr_rip, 16:s06_misfire, 17:s06_cat_ratio, 18:s05_b1s1_vmin, 19:s05_b1s1_sw,
# 20:s05_b1s2_vmin, 21:s05_b1s2_sw
def generate_synthetic_dataset(samples_per_class=1800, seed=42):
    rng = np.random.default_rng(seed)
    X_list, y_list = [], []

    for cls_id in range(len(CLASS_NAMES)):
        for _ in range(samples_per_class):
            is_idle = rng.random() < 0.65

            if is_idle:
                rpm = rng.normal(760, 18)
                speed = 0.0
                load = rng.normal(24.0, 2.2)
                map_kpa = rng.normal(33.0, 1.8)
                maf = rng.normal(2.7, 0.25)
                throttle = rng.normal(12.5, 0.9)
                timing = rng.normal(6.5, 1.4)
            else:
                rpm = rng.uniform(1700, 3300)
                speed = rng.uniform(40, 95)
                load = rng.normal(46.0, 6.5)
                map_kpa = rng.normal(56.0, 8.5)
                maf = (rpm / 760.0) * rng.normal(3.1, 0.35)
                throttle = rng.normal(25.0, 4.0)
                timing = rng.normal(18.5, 3.0)

            ect = rng.normal(90.0, 3.2)
            iat = rng.normal(32.0, 5.0)
            stft1 = rng.normal(0.0, 1.8)
            ltft1 = rng.normal(0.5, 1.6)
            fuel_press = rng.normal(360.0, 8.0)

            rpm_rip = rng.uniform(8.0, 22.0)
            load_rip = rng.uniform(0.4, 1.6)
            map_rip = rng.uniform(0.4, 1.6)
            thr_rip = rng.uniform(0.1, 0.5)

            s06_misfire = float(rng.integers(0, 3))
            s06_cat_ratio = rng.uniform(0.20, 0.52)
            s05_b1s1_vmin = rng.uniform(0.08, 0.15)
            s05_b1s1_sw = rng.uniform(55.0, 90.0)
            s05_b1s2_vmin = rng.uniform(0.50, 0.65)
            s05_b1s2_sw = rng.uniform(140.0, 210.0)

            if cls_id == 1:  # Misfire / Spark Plug (умеренные пропуски свечи)
                if is_idle:
                    rpm = rng.normal(740, 22)
                    load = rng.normal(36.0, 3.0)
                    map_kpa = rng.normal(46.0, 2.8)
                    throttle = rng.normal(16.0, 1.1)
                rpm_rip = rng.uniform(55.0, 110.0)
                load_rip = rng.uniform(4.0, 8.5)
                map_rip = rng.uniform(3.5, 7.5)
                stft1 = rng.normal(13.0, 3.5)
                ltft1 = rng.normal(9.5, 2.8)
                s06_misfire = float(rng.integers(16, 55))
                s05_b1s1_vmin = rng.uniform(0.02, 0.06)

            elif cls_id == 2:  # Ignition Coil Fault (полный отказ цилиндра / катушки)
                if is_idle:
                    rpm = rng.normal(690, 30)
                    load = rng.normal(44.0, 3.5)
                    map_kpa = rng.normal(54.0, 3.5)
                    throttle = rng.normal(18.5, 1.3)
                rpm_rip = rng.uniform(120.0, 220.0)
                load_rip = rng.uniform(9.0, 16.0)
                map_rip = rng.uniform(8.0, 14.0)
                stft1 = rng.normal(21.0, 3.5)
                ltft1 = rng.normal(16.0, 3.0)
                s06_misfire = float(rng.integers(60, 180))
                s05_b1s1_vmin = rng.uniform(0.005, 0.03)

            elif cls_id == 3:  # Vacuum Leak (постоянный подсос воздуха)
                if is_idle:
                    rpm = rng.normal(850, 35)
                    map_kpa = rng.normal(46.0, 3.0)
                    maf = rng.normal(1.85, 0.22)
                    throttle = rng.normal(10.5, 0.9)
                stft1 = rng.normal(17.0, 3.0)
                ltft1 = rng.normal(16.5, 2.8)

            elif cls_id == 4:  # Brake Booster Leak (свежая резкая утечка)
                if is_idle:
                    rpm = rng.normal(930, 35)
                    map_kpa = rng.normal(52.0, 3.2)
                stft1 = rng.uniform(21.0, 28.0)
                ltft1 = rng.normal(1.0, 1.5)

            elif cls_id == 5:  # Rich Mixture / Leaking Injector
                stft1 = rng.normal(-17.5, 3.2)
                ltft1 = rng.normal(-15.5, 2.8)
                if is_idle:
                    rpm = rng.normal(705, 20)
                    timing = rng.normal(3.5, 1.4)
                s05_b1s1_vmin = rng.uniform(0.28, 0.48)

            elif cls_id == 6:  # Clogged Fuel Injectors (беднит только под нагрузкой!)
                if is_idle:
                    stft1 = rng.normal(2.5, 2.0)
                    ltft1 = rng.normal(4.0, 2.0)
                else:
                    stft1 = rng.uniform(17.0, 25.0)
                    ltft1 = rng.uniform(13.0, 20.0)
                    rpm_rip = rng.uniform(30.0, 65.0)

            elif cls_id == 7:  # Low Fuel Pressure
                fuel_press = rng.uniform(155.0, 245.0)
                stft1 = rng.normal(18.5, 3.2)
                ltft1 = rng.normal(14.5, 2.8)

            elif cls_id == 8:  # High Fuel Pressure (заклинил регулятор давления)
                fuel_press = rng.uniform(450.0, 560.0)
                stft1 = rng.normal(-16.5, 3.2)
                ltft1 = rng.normal(-14.0, 2.8)

            elif cls_id == 9:  # MAF Underreading
                maf = maf * rng.uniform(0.35, 0.55)
                stft1 = rng.normal(18.5, 3.0)
                ltft1 = rng.normal(14.0, 2.8)
                load = load * 0.55

            elif cls_id == 10:  # MAF Overreading
                maf = maf * rng.uniform(1.65, 2.15)
                stft1 = rng.normal(-18.0, 3.0)
                ltft1 = rng.normal(-13.5, 2.8)
                load = min(98.0, load * 1.55)

            elif cls_id == 11:  # MAP Sensor Fault
                map_kpa = rng.choice([rng.uniform(8.0, 14.0), rng.uniform(98.0, 105.0)])

            elif cls_id == 12:  # TPS / Throttle Body Fault
                thr_rip = rng.uniform(4.5, 12.0)
                throttle = rng.uniform(35.0, 75.0) if is_idle else throttle
                if is_idle:
                    rpm = rng.normal(780, 25)  # Обороты не растут пропорционально ДПДЗ

            elif cls_id == 13:  # IAC Valve Sticking
                if is_idle:
                    rpm = rng.uniform(1150, 1600)
                    rpm_rip = rng.uniform(95.0, 210.0)
                    thr_rip = rng.uniform(0.2, 0.8)

            elif cls_id == 14:  # O2 Sensor B1S1 Slow/Dead
                stft1 = rng.choice([-22.0, 22.0]) + rng.normal(0.0, 2.0)
                ltft1 = rng.normal(0.0, 1.8)
                s05_b1s1_sw = rng.uniform(220.0, 480.0)
                s05_b1s1_vmin = rng.uniform(0.36, 0.50)

            elif cls_id == 15:  # O2 Sensor B1S2 Fault
                s05_b1s2_vmin = rng.choice([rng.uniform(0.01, 0.12), rng.uniform(0.85, 1.05)])
                s05_b1s2_sw = rng.uniform(380.0, 750.0)

            elif cls_id == 16:  # Catalyst Degradation
                s06_cat_ratio = rng.uniform(0.88, 1.35)
                s05_b1s2_vmin = rng.uniform(0.12, 0.28)  # Второй зонд начинает повторять первый

            elif cls_id == 17:  # Clogged Exhaust / Cat Backpressure
                map_kpa = rng.uniform(76.0, 95.0)
                if not is_idle:
                    throttle = rng.uniform(45.0, 68.0)
                timing = rng.normal(2.0, 1.8)
                s06_cat_ratio = rng.uniform(0.75, 1.15)

            elif cls_id == 18:  # EGR Valve Stuck Open
                if is_idle:
                    rpm = rng.normal(630, 35)
                    map_kpa = rng.normal(52.0, 3.5)
                    rpm_rip = rng.uniform(45.0, 95.0)
                stft1 = rng.normal(15.0, 3.0)

            elif cls_id == 19:  # EGR Valve Stuck Closed
                if is_idle:
                    stft1 = rng.normal(6.5, 1.5)
                    timing = rng.normal(4.0, 1.0)
                    ect = rng.normal(95.0, 2.0)
                else:
                    timing = rng.normal(9.0, 2.0)   # Детонация при крейсерской загрузке -> откат УОЗ
                    ect = rng.normal(99.0, 2.5)
                    stft1 = rng.normal(-6.5, 2.0)

            elif cls_id == 20:  # Engine Overheat
                ect = rng.uniform(110.0, 128.0)
                timing = rng.normal(-1.5, 1.5)
                iat = rng.normal(48.0, 5.5)

            elif cls_id == 21:  # Thermostat Stuck Open
                ect = rng.uniform(48.0, 66.0)
                ltft1 = rng.normal(8.5, 2.0)

            elif cls_id == 22:  # IAT Sensor Fault
                iat = rng.choice([rng.uniform(-40.0, -32.0), rng.uniform(85.0, 115.0)])
                stft1 = rng.normal(-11.0 if iat < 0 else 11.0, 2.5)

            elif cls_id == 23:  # Knock Sensor / Timing Retard
                timing = rng.uniform(-8.0, -2.0)
                ect = rng.normal(90.0, 2.8)
                load = rng.normal(load + 5.0, 2.5)

            total_ft, air_ratio, idle_flag = compute_derived_features(
                stft1, ltft1, maf, rpm, map_kpa, speed, throttle
            )

            features = [
                load, ect, stft1, ltft1, fuel_press,
                map_kpa, rpm, speed, timing, iat,
                maf, throttle, rpm_rip, load_rip, map_rip,
                thr_rip, s06_misfire, s06_cat_ratio,
                s05_b1s1_vmin, s05_b1s1_sw, s05_b1s2_vmin, s05_b1s2_sw,
                total_ft, air_ratio, idle_flag
            ]
            X_list.append(features)
            y_list.append(cls_id)

    return np.array(X_list, dtype=np.float32), np.array(y_list, dtype=np.int64)

def load_real_csv_logs(logs_dir, window_size=8, oversample_factor=15):
    """
    Читает реальные телеметрические логи (ecu_telemetry.csv), скачанные с RF-Bridge,
    нарезает их на скользящие окна по 8 замеров (как в ESP32-S3) и возвращает (X_real, y_real)
    размерностью 25 признаков.
    """
    if not os.path.isdir(logs_dir):
        os.makedirs(logs_dir, exist_ok=True)
        return np.empty((0, 25), dtype=np.float32), np.empty((0,), dtype=np.int64)

    csv_files = sorted(glob.glob(os.path.join(logs_dir, "*.csv")))
    if not csv_files:
        return np.empty((0, 25), dtype=np.float32), np.empty((0,), dtype=np.int64)

    X_real, y_real = [], []

    for fpath in csv_files:
        fname = os.path.basename(fpath)
        forced_cls = None
        if len(fname) >= 3 and fname[:2].isdigit() and fname[2] == '_':
            val = int(fname[:2])
            if 0 <= val < len(CLASS_NAMES):
                forced_cls = val

        rows = []
        with open(fpath, "r", encoding="utf-8", errors="ignore") as f:
            sample = f.read(1024)
            f.seek(0)
            delim = ";" if sample.count(";") >= sample.count(",") else ","
            reader = csv.DictReader(f, delimiter=delim)
            for r in reader:
                try:
                    cls_id = forced_cls if forced_cls is not None else int(float(r.get("class_id", 0)))
                    if cls_id < 0 or cls_id >= len(CLASS_NAMES):
                        continue
                    rows.append({
                        "cls": cls_id,
                        "rpm": float(r.get("rpm", 760)),
                        "load": float(r.get("load", 24)),
                        "ect": float(r.get("ect", 90)),
                        "stft1": float(r.get("stft1", 0)),
                        "ltft1": float(r.get("ltft1", 0)),
                        "fuel_press": float(r.get("fuel_press", 360)),
                        "map_kpa": float(r.get("map_kpa", 33)),
                        "speed": float(r.get("speed", 0)),
                        "timing": float(r.get("timing", 6.5)),
                        "iat": float(r.get("iat", 32)),
                        "maf": float(r.get("maf", 2.7)),
                        "throttle": float(r.get("throttle", 12.5)),
                        "misfire": float(r.get("misfire_s06", 0)),
                    })
                except (ValueError, TypeError):
                    continue

        if len(rows) < window_size:
            print(f"   [CSV] {fname}: пропущен (мало строк: {len(rows)} < {window_size})")
            continue

        added_windows = 0
        for i in range(len(rows) - window_size + 1):
            win = rows[i : i + window_size]
            last = win[-1]
            cls_id = last["cls"]

            rpms = [w["rpm"] for w in win]
            loads = [w["load"] for w in win]
            maps = [w["map_kpa"] for w in win]
            thrs = [w["throttle"] for w in win]

            mean_load = float(np.mean(loads))
            mean_map = float(np.mean(maps))
            mean_rpm = float(np.mean(rpms))
            mean_thr = float(np.mean(thrs))

            # Восстанавливаем характерные поля Mode $05/$06 для совместимости с 25 входами
            s06_cat = 1.02 if cls_id in (16, 17) else 0.35
            s05_b1s1_v = 0.04 if cls_id in (1, 2, 3, 4) else (0.42 if cls_id == 14 else 0.11)
            s05_b1s1_sw = 290.0 if cls_id == 14 else 70.0
            s05_b1s2_v = 0.18 if cls_id == 16 else (0.04 if cls_id == 15 else 0.58)
            s05_b1s2_sw = 460.0 if cls_id == 15 else 170.0

            # 3 производных физических признака (строго как в ESP32-S3 RunTinyMlInference)
            total_ft, air_ratio, idle_flag = compute_derived_features(
                last["stft1"], last["ltft1"], last["maf"],
                mean_rpm, mean_map, last["speed"], mean_thr
            )

            feat = [
                mean_load,
                last["ect"],
                last["stft1"],
                last["ltft1"],
                last["fuel_press"],
                mean_map,
                mean_rpm,
                last["speed"],
                last["timing"],
                last["iat"],
                last["maf"],
                mean_thr,
                float(np.max(rpms) - np.min(rpms)),
                float(np.max(loads) - np.min(loads)),
                float(np.max(maps) - np.min(maps)),
                float(np.max(thrs) - np.min(thrs)),
                last["misfire"],
                s06_cat,
                s05_b1s1_v,
                s05_b1s1_sw,
                s05_b1s2_v,
                s05_b1s2_sw,
                total_ft,
                air_ratio,
                idle_flag,
            ]
            X_real.append(feat)
            y_real.append(cls_id)
            added_windows += 1

        print(f"   [CSV] {fname}: загружено {added_windows} окон (класс: {forced_cls if forced_cls is not None else 'из файла'})")

    if not X_real:
        return np.empty((0, 25), dtype=np.float32), np.empty((0,), dtype=np.int64)

    X_arr = np.repeat(np.array(X_real, dtype=np.float32), oversample_factor, axis=0)
    y_arr = np.repeat(np.array(y_real, dtype=np.int64), oversample_factor, axis=0)
    return X_arr, y_arr

def predict_mlp(X, W1, b1, W2, b2):
    a1 = np.maximum(0.0, X @ W1 + b1)
    logits = a1 @ W2 + b2
    logits -= np.max(logits, axis=1, keepdims=True)
    exp_l = np.exp(logits)
    return exp_l / np.sum(exp_l, axis=1, keepdims=True)


def train_mlp(X_train, y_train, X_val, y_val, hidden_dim=64, epochs=220, lr=0.004, batch_size=128, weight_decay=1e-4):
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

            dlogits = (probs - yb) / bs
            dW2 = a1.T @ dlogits + weight_decay * W2
            db2 = np.sum(dlogits, axis=0)
            da1 = dlogits @ W2.T
            dz1 = da1 * (z1 > 0)
            dW1 = xb.T @ dz1 + weight_decay * W1
            db1 = np.sum(dz1, axis=0)

            t += 1
            grads = [dW1, db1, dW2, db2]
            for i in range(4):
                m[i] = 0.9 * m[i] + 0.1 * grads[i]
                v[i] = 0.999 * v[i] + 0.001 * (grads[i] ** 2)
                m_hat = m[i] / (1.0 - 0.9 ** t)
                v_hat = v[i] / (1.0 - 0.999 ** t)
                params[i] -= lr * m_hat / (np.sqrt(v_hat) + 1e-8)

        if epoch % 40 == 0 or epoch == epochs:
            val_preds = predict_mlp(X_val, W1, b1, W2, b2).argmax(axis=1)
            acc = np.mean(val_preds == y_val) * 100.0
            print(f"Epoch {epoch:3d}/{epochs} | Validation Accuracy: {acc:.2f}%")

    return W1, b1, W2, b2


def export_binary_model(bin_path, mean, std, W1, b1, W2, b2):
    in_dim, hid_dim = W1.shape
    out_dim = W2.shape[1]
    os.makedirs(os.path.dirname(bin_path), exist_ok=True)
    with open(bin_path, "wb") as f:
        f.write(b"TML1")
        f.write(struct.pack("<III", in_dim, hid_dim, out_dim))
        for arr in (mean, std, W1, b1, W2, b2):
            f.write(np.asarray(arr, dtype="<f4").tobytes())
    print(f"[OK] Бинарная OTA-модель сохранена в {bin_path} ({os.path.getsize(bin_path)} байт)")


def export_cpp_header(filepath, mean, std, W1, b1, W2, b2):
    in_dim, hid_dim = W1.shape
    out_dim = W2.shape[1]

    def fmt_arr(arr):
        return ", ".join(f"{val:.6f}f" for val in arr.flatten())

    code = f"""#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace TinyDiagModel {{

constexpr int INPUT_DIM   = {in_dim};
constexpr int HIDDEN_DIM  = {hid_dim};
constexpr int NUM_CLASSES = {out_dim};

static const float DEFAULT_MEAN[INPUT_DIM] = {{ {fmt_arr(mean)} }};
static const float DEFAULT_STD[INPUT_DIM]  = {{ {fmt_arr(std)} }};

static const float DEFAULT_W1[INPUT_DIM * HIDDEN_DIM]   = {{ {fmt_arr(W1)} }};
static const float DEFAULT_B1[HIDDEN_DIM]               = {{ {fmt_arr(b1)} }};
static const float DEFAULT_W2[HIDDEN_DIM * NUM_CLASSES] = {{ {fmt_arr(W2)} }};
static const float DEFAULT_B2[NUM_CLASSES]              = {{ {fmt_arr(b2)} }};

inline float featMean[INPUT_DIM];
inline float featStd[INPUT_DIM];
inline float w1[INPUT_DIM * HIDDEN_DIM];
inline float b1[HIDDEN_DIM];
inline float w2[HIDDEN_DIM * NUM_CLASSES];
inline float b2[NUM_CLASSES];
inline bool  loadedFromLittleFs = false;

inline void LoadDefaultWeights() {{
    memcpy(featMean, DEFAULT_MEAN, sizeof(featMean));
    memcpy(featStd,  DEFAULT_STD,  sizeof(featStd));
    memcpy(w1,       DEFAULT_W1,   sizeof(w1));
    memcpy(b1,       DEFAULT_B1,   sizeof(b1));
    memcpy(w2,       DEFAULT_W2,   sizeof(w2));
    memcpy(b2,       DEFAULT_B2,   sizeof(b2));
    loadedFromLittleFs = false;
}}

inline bool LoadWeightsFromBuffer(const uint8_t* data, size_t len) {{
    constexpr size_t EXPECTED_BYTES = 16 + sizeof(featMean) + sizeof(featStd) +
                                      sizeof(w1) + sizeof(b1) + sizeof(w2) + sizeof(b2);
    if (!data || len != EXPECTED_BYTES) return false;
    if (memcmp(data, "TML1", 4) != 0) return false;

    uint32_t dims[3] = {{0}};
    memcpy(dims, data + 4, 12);
    if (dims[0] != INPUT_DIM || dims[1] != HIDDEN_DIM || dims[2] != NUM_CLASSES) return false;

    size_t off = 16;
    memcpy(featMean, data + off, sizeof(featMean)); off += sizeof(featMean);
    memcpy(featStd,  data + off, sizeof(featStd));  off += sizeof(featStd);
    memcpy(w1,       data + off, sizeof(w1));       off += sizeof(w1);
    memcpy(b1,       data + off, sizeof(b1));       off += sizeof(b1);
    memcpy(w2,       data + off, sizeof(w2));       off += sizeof(w2);
    memcpy(b2,       data + off, sizeof(b2));
    loadedFromLittleFs = true;
    return true;
}}

inline int Predict(const float rawFeatures[INPUT_DIM], float outProbs[NUM_CLASSES]) {{
    float xNorm[INPUT_DIM];
    for (int i = 0; i < INPUT_DIM; ++i) {{
        float s = (featStd[i] > 1e-6f) ? featStd[i] : 1.0f;
        xNorm[i] = (rawFeatures[i] - featMean[i]) / s;
    }}

    float hidden[HIDDEN_DIM];
    for (int h = 0; h < HIDDEN_DIM; ++h) {{
        float sum = b1[h];
        for (int i = 0; i < INPUT_DIM; ++i) {{
            sum += xNorm[i] * w1[i * HIDDEN_DIM + h];
        }}
        hidden[h] = (sum > 0.0f) ? sum : 0.0f;
    }}

    float logits[NUM_CLASSES];
    float maxLogit = -1e30f;
    for (int c = 0; c < NUM_CLASSES; ++c) {{
        float sum = b2[c];
        for (int h = 0; h < HIDDEN_DIM; ++h) {{
            sum += hidden[h] * w2[h * NUM_CLASSES + c];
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
    print(f"[OK] Резервный C++ заголовок сохранён в {filepath} ({os.path.getsize(filepath)} байт)")


if __name__ == "__main__":
    base_dir = os.path.dirname(os.path.abspath(__file__))
    print("1. Генерация датасета OBD-II (24 класса, 43 200 примеров)...")
    X, y = generate_synthetic_dataset(samples_per_class=1800)

    logs_dir = os.path.join(base_dir, "logs")
    print(f"   Проверка реальных логов в {logs_dir}...")
    X_real, y_real = load_real_csv_logs(logs_dir, window_size=8, oversample_factor=15)
    if len(X_real) > 0:
        print(f"   [OK] Добавлено {len(X_real)} обучающих примеров из реальных CSV-логов!")
        X = np.vstack([X, X_real])
        y = np.concatenate([y, y_real])

    rng = np.random.default_rng(77)
    idx = rng.permutation(len(X))
    X, y = X[idx], y[idx]

    split = int(0.8 * len(X))
    X_train, y_train = X[:split], y[:split]
    X_val, y_val = X[split:], y[split:]

    mean = X_train.mean(axis=0)
    std = X_train.std(axis=0) + 1e-6

    print("2. Обучение нейросети (22 -> 64 -> 24)...")
    W1, b1, W2, b2 = train_mlp((X_train - mean) / std, y_train, (X_val - mean) / std, y_val)

    base_dir = os.path.dirname(__file__)
    export_cpp_header(os.path.join(base_dir, "..", "include", "model_data.h"), mean, std, W1, b1, W2, b2)
    export_binary_model(os.path.join(base_dir, "model.bin"), mean, std, W1, b1, W2, b2)


