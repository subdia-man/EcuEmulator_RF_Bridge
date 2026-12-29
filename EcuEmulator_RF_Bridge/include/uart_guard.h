#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <cstring>

// ============================================================================
// ПОТОКОБЕЗОПАСНЫЙ КОЛЬЦЕВОЙ БУФЕР TX И АНТИСПАМ ДЛЯ UART (STM32)
// ============================================================================
enum class TxSource : uint8_t {
    ElmBle    = 0,
    ElmWifi   = 1,
    StudioTcp = 2,
    LoRaRf    = 3,
    WebApi    = 4
};

struct TxFrame {
    TxSource source;
    uint16_t len;
    uint8_t  data[128];
};

class UartTxGuard {
public:
    static constexpr size_t QUEUE_CAPACITY = 24; // Кольцевой буфер на 24 кадра

    struct RateBucket {
        float    tokens;
        float    maxTokens;
        float    refillPerSec;
        uint32_t lastMs;
    };

    void begin() {
        uint32_t now = millis();
        // Настройка лимитов для каждого канала
        buckets_[static_cast<int>(TxSource::ElmBle)]    = { 15.0f, 15.0f, 30.0f, now }; // до 30 ком/сек
        buckets_[static_cast<int>(TxSource::ElmWifi)]   = { 15.0f, 15.0f, 30.0f, now }; // до 30 ком/сек
        buckets_[static_cast<int>(TxSource::StudioTcp)] = { 64.0f, 64.0f, 200.0f, now }; // высокий лимит для прошивки слотов
        buckets_[static_cast<int>(TxSource::LoRaRf)]    = {  5.0f,  5.0f,  8.0f, now }; // до 8 нажатий/сек
        buckets_[static_cast<int>(TxSource::WebApi)]    = {  4.0f,  4.0f,  6.0f, now }; // до 6 команд/сек

        head_ = 0;
        tail_ = 0;
        count_ = 0;
        droppedSpam_ = 0;
        droppedOverflow_ = 0;
        lastLoraSig_ = 0;
        lastLoraMs_ = 0;
    }

    // Потокобезопасная постановка пакета в кольцевой буфер (можно вызывать из BLE-задачи!)
    bool enqueue(TxSource src, const uint8_t* payload, size_t len) {
        if (!payload || len == 0 || len > sizeof(TxFrame::data)) {
            return false;
        }

        uint32_t now = millis();

        // 1. Дедупликация для радиопульта LoRa (отсекаем повторные посылки в течение 220 мс)
        if (src == TxSource::LoRaRf && len >= 3) {
            uint32_t sig = (static_cast<uint32_t>(payload[0]) << 16) |
                           (static_cast<uint32_t>(payload[1]) << 8)  |
                            static_cast<uint32_t>(payload[2]);
            if (sig == lastLoraSig_ && (now - lastLoraMs_) < 220) {
                droppedSpam_++;
                return false;
            }
            lastLoraSig_ = sig;
            lastLoraMs_ = now;
        }

        // 2. Проверка Token Bucket для источника
        if (!consumeToken(src, now)) {
            droppedSpam_++;
            return false;
        }

        // 3. Атомарная запись в кольцевой буфер (критическая секция FreeRTOS)
        bool pushed = false;
        portENTER_CRITICAL(&mux_);
        if (count_ < QUEUE_CAPACITY) {
            TxFrame& slot = ring_[head_];
            slot.source = src;
            slot.len = static_cast<uint16_t>(len);
            memcpy(slot.data, payload, len);

            head_ = (head_ + 1) % QUEUE_CAPACITY;
            count_++;
            pushed = true;
        } else {
            // При переполнении очереди отбрасываем новый флуд-пакет, сохраняя стабильность UART
            droppedOverflow_++;
        }
        portEXIT_CRITICAL(&mux_);

        return pushed;
    }

    // Извлечение очередного кадра (вызывается строго из основного потока loop())
    bool pop(TxFrame& outFrame) {
        bool hasItem = false;
        portENTER_CRITICAL(&mux_);
        if (count_ > 0) {
            outFrame = ring_[tail_];
            tail_ = (tail_ + 1) % QUEUE_CAPACITY;
            count_--;
            hasItem = true;
        }
        portEXIT_CRITICAL(&mux_);
        return hasItem;
    }

    // Очистка очереди (например, перед экстренной командой сброса или смены режима)
    void clear() {
        portENTER_CRITICAL(&mux_);
        head_ = 0;
        tail_ = 0;
        count_ = 0;
        portEXIT_CRITICAL(&mux_);
    }

    size_t pendingCount() const { return count_; }
    uint32_t droppedSpamCount() const { return droppedSpam_; }
    uint32_t droppedOverflowCount() const { return droppedOverflow_; }

private:
    bool consumeToken(TxSource src, uint32_t nowMs) {
        int idx = static_cast<int>(src);
        if (idx < 0 || idx >= 5) return false;

        portENTER_CRITICAL(&mux_);
        RateBucket& b = buckets_[idx];
        if (nowMs > b.lastMs) {
            float dt = static_cast<float>(nowMs - b.lastMs) / 1000.0f;
            b.tokens = min(b.maxTokens, b.tokens + dt * b.refillPerSec);
            b.lastMs = nowMs;
        }
        bool ok = false;
        if (b.tokens >= 1.0f) {
            b.tokens -= 1.0f;
            ok = true;
        }
        portEXIT_CRITICAL(&mux_);
        return ok;
    }

    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
    TxFrame      ring_[QUEUE_CAPACITY];
    size_t       head_ = 0;
    size_t       tail_ = 0;
    size_t       count_ = 0;

    RateBucket   buckets_[5];
    uint32_t     lastLoraSig_ = 0;
    uint32_t     lastLoraMs_  = 0;
    volatile uint32_t droppedSpam_     = 0;
    volatile uint32_t droppedOverflow_ = 0;
};