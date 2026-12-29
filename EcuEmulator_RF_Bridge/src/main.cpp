#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <U8g2lib.h>
#include <RadioLib.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <LittleFS.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include "model_data.h"
#include "web_ui.h"
#include "elm_parser.h"
#include "uart_guard.h"

UartTxGuard txGuard;
// ============================================================================
// 1. НАСТРОЙКИ WI-FI И UART ДЛЯ СВЯЗИ С STM32
// ============================================================================
const char* WIFI_STA_SSID = "TP-Link_F4B8";
const char* WIFI_STA_PASS = "14109652";

const char* WIFI_AP_SSID  = "ECU-Emulator-WiFi";    // Резервная точка доступа (IP: 192.168.4.1)
const char* WIFI_AP_PASS  = "12345678";

constexpr uint16_t TCP_PORT_STUDIO = 8888;          // Мост для ECU Emulator Studio (0xAA..0x06)
constexpr uint16_t TCP_PORT_ELM327 = 35000;         // Стандартный Wi-Fi ELM327

constexpr int STM32_RX_PIN  = 47;                   // Подключить к PB6 (USART1_TX STM32)
constexpr int STM32_TX_PIN  = 48;                   // Подключить к PB7 (USART1_RX STM32)
constexpr uint32_t STM32_BAUD = 57600;

// ============================================================================
// 2. ПИНЫ ПЕРИФЕРИИ HELTEC WIFI LORA 32 V3 (HTIT-WB32LAF)
// ============================================================================
constexpr int VEXT_CTRL_PIN = 36;
constexpr int OLED_SDA_PIN  = 17;
constexpr int OLED_SCL_PIN  = 18;
constexpr int OLED_RST_PIN  = 21;

constexpr int LORA_NSS_PIN  = 8;
constexpr int LORA_SCK_PIN  = 9;
constexpr int LORA_MOSI_PIN = 10;
constexpr int LORA_MISO_PIN = 11;
constexpr int LORA_RST_PIN  = 12;
constexpr int LORA_BUSY_PIN = 13;
constexpr int LORA_DIO1_PIN = 14;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, OLED_RST_PIN, OLED_SCL_PIN, OLED_SDA_PIN);
SPIClass loraSpi(HSPI);
SX1262 radio = new Module(LORA_NSS_PIN, LORA_DIO1_PIN, LORA_RST_PIN, LORA_BUSY_PIN, loraSpi);

// ============================================================================
// 3. BLE GATT ELM327 (FFF0 / FFF1 / FFF2)
// ============================================================================
// Используем стандартные 16-битные UUID BLE ELM327 (занимают минимум места в рекламном пакете)
#define ELM_SERVICE_UUID        "FFF0"
#define ELM_CHAR_NOTIFY_UUID    "FFF1"
#define ELM_CHAR_WRITE_UUID     "FFF2"

NimBLEServer*         pBleServer     = nullptr;
NimBLECharacteristic* pBleNotifyChar = nullptr;
bool                  bleConnected   = false;

// ============================================================================
// 4. WI-FI TCP СЕРВЕРЫ И ВЕБ-СЕРВЕР ДИАГНОСТИКИ (ПОРТ 80)
// ============================================================================
WiFiServer studioServer(TCP_PORT_STUDIO);
WiFiServer elmServer(TCP_PORT_ELM327);
WiFiClient studioClient;
WiFiClient elmClient;
WebServer  webServer(80);

enum class ActiveRoute : uint8_t {
    Elm327 = 0,
    Studio = 1
};

ActiveRoute currentRoute = ActiveRoute::Elm327;
bool        loraReady    = false;
uint32_t    loraRxCount  = 0;
String      lastLoraCmd  = "NONE";
uint32_t    lastOledMs   = 0;

Preferences prefs;
bool realCarMode = false; // false = Стенд STM32, true = Сканер реального авто

volatile bool loraPacketFlag = false;
void IRAM_ATTR onLoraDio1() {
    loraPacketFlag = true;
}

// ============================================================================
// 5. ФОНОВЫЙ СБОРЩИК ДАННЫХ С STM32 И ДВИЖОК TINYML
// ============================================================================
DiagTelemetry diagState;

const char* const POLL_COMMANDS[] = {
    "01 04\r", "01 05\r", "01 06\r", "01 07\r",
    "01 0A\r", "01 0B\r", "01 0C\r", "01 0D\r",
    "01 0E\r", "01 0F\r", "01 10\r", "01 11\r",
    "06 A2\r", "06 A3\r", "06 21\r",
    "05 07 01\r", "05 05 01\r", "05 07 02\r", "05 05 02\r",
    "09 02\r", "03\r"
};

constexpr int POLL_CMD_COUNT = sizeof(POLL_COMMANDS) / sizeof(POLL_COMMANDS[0]);
int      pollStep       = 0;
uint32_t lastPollMs     = 0;
bool     bgPollActive   = false;
char     bgLineBuf[192] = {0};
int      bgLineLen      = 0;

void RunTinyMlInference() {
    int n = (diagState.histCount > 0) ? diagState.histCount : 1;
    float rpmSum = 0, rpmMin = 1e9f, rpmMax = -1e9f;
    float loadSum = 0, loadMin = 1e9f, loadMax = -1e9f;
    float mapSum = 0, mapMin = 1e9f, mapMax = -1e9f;
    float thrSum = 0, thrMin = 1e9f, thrMax = -1e9f;

    for (int i = 0; i < n; ++i) {
        float r = diagState.histRpm[i];
        rpmSum += r;
        if (r < rpmMin) rpmMin = r;
        if (r > rpmMax) rpmMax = r;

        float l = diagState.histLoad[i];
        loadSum += l;
        if (l < loadMin) loadMin = l;
        if (l > loadMax) loadMax = l;

        float m = diagState.histMap[i];
        mapSum += m;
        if (m < mapMin) mapMin = m;
        if (m > mapMax) mapMax = m;

        float t = diagState.histThr[i];
        thrSum += t;
        if (t < thrMin) thrMin = t;
        if (t > thrMax) thrMax = t;
    }

    const float meanLoad = loadSum / n;
    const float meanMap  = mapSum / n;
    const float meanRpm  = rpmSum / n;
    const float meanThr  = thrSum / n;

    const float totalFuelTrim = diagState.stft1 + diagState.ltft1;
    const float denom         = (meanRpm * meanMap > 1000.0f) ? (meanRpm * meanMap) : 1000.0f;
    const float airDensityRat = (diagState.maf * 10000.0f) / denom;
    const float isIdleFlag    = (diagState.speed < 3.0f && meanThr < 16.0f) ? 1.0f : 0.0f;

    float features[TinyDiagModel::INPUT_DIM] = {
        meanLoad,
        diagState.ect,
        diagState.stft1,
        diagState.ltft1,
        diagState.fuelPress,
        meanMap,
        meanRpm,
        diagState.speed,
        diagState.timing,
        diagState.iat,
        diagState.maf,
        meanThr,
        (n > 1) ? (rpmMax - rpmMin) : 12.0f,
        (n > 1) ? (loadMax - loadMin) : 1.0f,
        (n > 1) ? (mapMax - mapMin) : 1.0f,
        (n > 1) ? (thrMax - thrMin) : 0.2f,
        diagState.s06MisfireMax,
        diagState.s06CatRatio,
        diagState.s05O2Vmin,
        diagState.s05O2SwTime,
        diagState.s05B1S2Vmin,
        diagState.s05B1S2SwTime,
        totalFuelTrim,
        airDensityRat,
        isIdleFlag
    };

    float rawProbs[TinyDiagModel::NUM_CLASSES] = {0.0f};
    TinyDiagModel::Predict(features, rawProbs);

    // Записываем свежий вектор вероятностей в кольцевой буфер на 3 шага
    for (int c = 0; c < TinyDiagModel::NUM_CLASSES; ++c) {
        diagState.probHist[diagState.probHistIdx][c] = rawProbs[c];
    }
    diagState.probHistIdx = (diagState.probHistIdx + 1) % 3;
    if (diagState.probHistCount < 3) {
        diagState.probHistCount++;
    }

    // Усредняем вероятности по накопленным кадрам (1..3) и выбираем лидирующий класс
    int best = 0;
    const float invCount = 1.0f / static_cast<float>(diagState.probHistCount);
    for (int c = 0; c < TinyDiagModel::NUM_CLASSES; ++c) {
        float sum = 0.0f;
        for (int k = 0; k < diagState.probHistCount; ++k) {
            sum += diagState.probHist[k][c];
        }
        diagState.probs[c] = sum * invCount;
        if (diagState.probs[c] > diagState.probs[best]) {
            best = c;
        }
    }

    diagState.bestClass = best;
    diagState.lastUpdateMs = millis();
    diagState.hasLink = true;
}

// ============================================================================
// 6. ВЕБ-СТРАНИЦА ДИАГНОСТИКИ (HTML + JS В FLASH)
// ============================================================================

void handleWebRoot() {
    webServer.send_P(200, "text/html", INDEX_HTML);
}

void handleApiDiag() {
    String json = "{";
    json += "\"hasLink\":" + String(diagState.hasLink ? "true" : "false") + ",";
    json += "\"carMode\":" + String(realCarMode ? "true" : "false") + ",";
    json += "\"bestClass\":" + String(diagState.bestClass) + ",";
    json += "\"vin\":\"" + String(diagState.vinStr) + "\",";
    json += "\"dtcs\":\"" + String(diagState.dtcListStr) + "\",";
    json += "\"modelSrc\":\"" + String(TinyDiagModel::loadedFromLittleFs ? "LittleFS (OTA)" : "Built-in Flash") + "\",";
    json += "\"spamDrop\":" + String(txGuard.droppedSpamCount()) + ",";
    json += "\"uartOverflow\":" + String(txGuard.droppedOverflowCount()) + ",";
    json += "\"probs\":[";
    for (int i = 0; i < TinyDiagModel::NUM_CLASSES; ++i) {
        if (i > 0) json += ",";
        json += String(diagState.probs[i], 4);
    }
    json += "],\"pids\":{";
    json += "\"rpm\":" + String(diagState.rpm, 1) + ",";
    json += "\"load\":" + String(diagState.load, 1) + ",";
    json += "\"ect\":" + String(diagState.ect, 1) + ",";
    json += "\"stft1\":" + String(diagState.stft1, 1) + ",";
    json += "\"ltft1\":" + String(diagState.ltft1, 1) + ",";
    json += "\"fuelPress\":" + String(diagState.fuelPress, 1) + ",";
    json += "\"mapKpa\":" + String(diagState.mapKpa, 1) + ",";
    json += "\"speed\":" + String(diagState.speed, 1) + ",";
    json += "\"timing\":" + String(diagState.timing, 1) + ",";
    json += "\"maf\":" + String(diagState.maf, 2) + ",";
    json += "\"throttle\":" + String(diagState.throttle, 1) + ",";
    json += "\"misfire\":" + String(diagState.s06MisfireMax, 0);
    json += "}}";
    webServer.send(200, "application/json", json);
}

// ============================================================================
// 7. КОЛЛБЭКИ BLE, OLED, WI-FI И LORA
// ============================================================================
uint16_t negotiatedMtu = 23;
class ElmBleServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo&) override {
        bleConnected = true;
        negotiatedMtu = 23;
    }
    void onDisconnect(NimBLEServer* s, NimBLEConnInfo&, int) override {
    bleConnected = false;
    negotiatedMtu = 23;
    Serial1.print("ATPC\r");
    s->getAdvertising()->start();
    }

    void onMTUChange(uint16_t MTU, NimBLEConnInfo&) override {
        negotiatedMtu = MTU;
    }
};

class ElmBleWriteCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar, NimBLEConnInfo&) override {
        std::string rxVal = pChar->getValue();
        if (!rxVal.empty()) {
            // Кладём в потокобезопасный кольцевой буфер с проверкой антиспама
            txGuard.enqueue(
                TxSource::ElmBle,
                reinterpret_cast<const uint8_t*>(rxVal.data()),
                rxVal.size()
            );
        }
    }
};

void updateOledDisplay() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tf);
    u8g2.drawStr(0, 10, realCarMode ? "ECU AI Car Scanner" : "ECU RF-Bridge + AI");
    u8g2.drawHLine(0, 13, 128);

    String ipStr = (WiFi.getMode() == WIFI_AP)
        ? ("AP: " + WiFi.softAPIP().toString())
        : ("IP: " + WiFi.localIP().toString());
    u8g2.drawStr(0, 26, ipStr.c_str());

    char clientLine[32];
    snprintf(clientLine, sizeof(clientLine), "STU:%c ELM:%c BLE:%c",
             (studioClient && studioClient.connected()) ? 'Y' : '-',
             (elmClient && elmClient.connected()) ? 'Y' : '-',
             bleConnected ? 'Y' : '-');
    u8g2.drawStr(0, 40, clientLine);

    uint32_t totalDropped = txGuard.droppedSpamCount() + txGuard.droppedOverflowCount();
    char bottomLine[32];
    if (totalDropped > 0) {
        snprintf(bottomLine, sizeof(bottomLine), "SHIELD:OK DROP:%lu", (unsigned long)totalDropped);
    } else {
        snprintf(bottomLine, sizeof(bottomLine), "LoRa:%s #%lu %s",
                 loraReady ? "OK" : "ERR",
                 (unsigned long)loraRxCount,
                 lastLoraCmd.c_str());
    }
    u8g2.drawStr(0, 56, bottomLine);
    u8g2.sendBuffer();
}

void handleApiCmd() {
    if (!webServer.hasArg("cmd")) {
        webServer.send(400, "application/json", "{\"ok\":false,\"msg\":\"Missing cmd\"}");
        return;
    }

    // Антиспам для HTTP-пульта (не чаще 6 команд в секунду)
    const uint8_t probe = 0x01;
    if (!txGuard.enqueue(TxSource::WebApi, &probe, 1)) {
        webServer.send(429, "application/json", "{\"ok\":false,\"msg\":\"Too Many Requests (AntiSpam)\"}");
        return;
    }
    txGuard.clear(); // Сбрасываем очередь перед синхронной сервисной транзакцией

    uint8_t cmd = static_cast<uint8_t>(strtoul(webServer.arg("cmd").c_str(), nullptr, 0));
    uint16_t arg = webServer.hasArg("arg")
        ? static_cast<uint16_t>(strtoul(webServer.arg("arg").c_str(), nullptr, 0))
        : 0;

    // 1. Останавливаем фоновый опросник и вычищаем остатки ответов из Serial1
    bgPollActive = false;
    delay(20);
    while (Serial1.available()) Serial1.read();

    // 2. Гарантированно возвращаем CDCProtocolTransceiver STM32 из UPLOAD_CATALOG в DEFAULT
    const uint8_t resetCmd[3] = { 0xAA, 0xFF, 0x06 };
    Serial1.write(resetCmd, 3);
    delay(15);
    while (Serial1.available()) Serial1.read();

    // 3. Отправляем команду веб-пульта: [0xAA, 0xBB, cmd, argH, argL, 0x06]
    uint8_t pkt[6] = {
        0xAA,
        0xBB,
        cmd,
        static_cast<uint8_t>((arg >> 8) & 0xFF),
        static_cast<uint8_t>(arg & 0xFF),
        0x06
    };
    Serial1.write(pkt, sizeof(pkt));
    // Сбрасываем буфер сглаживания вероятностей и скользящее окно PID при смене профиля или вбросе/сбросе DTC
    if (cmd == 0x01 || cmd == 0x02 || cmd == 0x03) {
        diagState.probHistIdx   = 0;
        diagState.probHistCount = 0;
        diagState.histCount     = 0;
    }
    delay(15);
    while (Serial1.available()) Serial1.read();

    webServer.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================================
// 8. ТЕЛЕМЕТРИЧЕСКИЙ РЕГИСТРАТОР ("ЧЁРНЫЙ ЯЩИК" В LITTLEFS -> CSV)
// ============================================================================
constexpr size_t MAX_CSV_LOG_BYTES = 256 * 1024; // Лимит 256 КБ (~1 час записи)
const char* CSV_HEADER = "uptime_s;class_id;conf_pct;rpm;load;ect;stft1;ltft1;fuel_press;map_kpa;speed;timing;iat;maf;throttle;misfire_s06;dtcs\n";

String   logRamBuffer;
uint32_t lastLogSampleMs = 0;
uint32_t lastLogFlushMs  = 0;
bool     logRecording    = true;

void flushTelemetryLogToFlash() {
    if (logRamBuffer.length() == 0) return;

    if (!LittleFS.exists("/telemetry.csv")) {
        File f = LittleFS.open("/telemetry.csv", "w");
        if (f) {
            f.print(CSV_HEADER);
            f.close();
        }
    } else {
        File fCheck = LittleFS.open("/telemetry.csv", "r");
        if (fCheck && fCheck.size() >= MAX_CSV_LOG_BYTES) {
            fCheck.close();
            LittleFS.remove("/telemetry_prev.csv");
            LittleFS.rename("/telemetry.csv", "/telemetry_prev.csv");
            File fNew = LittleFS.open("/telemetry.csv", "w");
            if (fNew) {
                fNew.print(CSV_HEADER);
                fNew.close();
            }
        } else if (fCheck) {
            fCheck.close();
        }
    }

    File fApp = LittleFS.open("/telemetry.csv", "a");
    if (fApp) {
        fApp.print(logRamBuffer);
        fApp.close();
        logRamBuffer = "";
    }
}

void appendTelemetrySample() {
    if (!logRecording || !diagState.hasLink) return;

    char line[220];
    snprintf(
        line, sizeof(line),
        "%lu;%d;%.1f;%.0f;%.1f;%.0f;%.1f;%.1f;%.0f;%.0f;%.0f;%.1f;%.0f;%.2f;%.1f;%.0f;%s\n",
        (unsigned long)(millis() / 1000),
        diagState.bestClass,
        diagState.probs[diagState.bestClass] * 100.0f,
        diagState.rpm, diagState.load, diagState.ect,
        diagState.stft1, diagState.ltft1, diagState.fuelPress,
        diagState.mapKpa, diagState.speed, diagState.timing,
        diagState.iat, diagState.maf, diagState.throttle,
        diagState.s06MisfireMax, diagState.dtcListStr
    );
    logRamBuffer += line;
}

void handleDownloadCsv() {
    flushTelemetryLogToFlash(); // Сбрасываем свежие данные из RAM перед скачиванием
    if (!LittleFS.exists("/telemetry.csv")) {
        webServer.send(200, "text/csv", CSV_HEADER);
        return;
    }
    File f = LittleFS.open("/telemetry.csv", "r");
    webServer.sendHeader("Content-Disposition", "attachment; filename=\"ecu_telemetry.csv\"");
    webServer.streamFile(f, "text/csv");
    f.close();
}

void handleClearCsv() {
    logRamBuffer = "";
    LittleFS.remove("/telemetry.csv");
    LittleFS.remove("/telemetry_prev.csv");
    webServer.send(200, "application/json", "{\"ok\":true,\"msg\":\"Лог телеметрии очищен\"}");
}

void handleToggleCsvRec() {
    logRecording = !logRecording;
    String resp = String("{\"ok\":true,\"recording\":") + (logRecording ? "true" : "false") + "}";
    webServer.send(200, "application/json", resp);
}

// Вспомогательная функция ожидания ответа от STM32 при чтении каталога слотов
int ReadSerial1Exact(uint8_t* dst, int targetLen, uint32_t timeoutMs) {
    int got = 0;
    uint32_t startMs = millis();
    while (got < targetLen && (millis() - startMs) < timeoutMs) {
        if (Serial1.available()) {
            dst[got++] = static_cast<uint8_t>(Serial1.read());
        } else {
            delay(1);
        }
    }
    return got;
}

void handleApiSlots() {
    static uint32_t lastSlotsReqMs = 0;
    if (millis() - lastSlotsReqMs < 350) {
        webServer.send(429, "application/json", "{\"ok\":false,\"msg\":\"Rate limited\",\"slots\":[]}");
        return;
    }
    lastSlotsReqMs = millis();
    txGuard.clear();

    // 1. Приостанавливаем фоновый опросник PID и вычищаем хвосты из буфера UART
    bgPollActive = false;
    delay(15);
    while (Serial1.available()) Serial1.read();

    // 2. Входим в режим чтения каталога Flash: [0xAA, 0xBB, 0x06] -> ждём [0xAA, 0x00, 0x06]
    const uint8_t cmdEnter[3] = { 0xAA, 0xBB, 0x06 };
    Serial1.write(cmdEnter, 3);

    uint8_t ack[3] = {0};
    if (ReadSerial1Exact(ack, 3, 400) != 3 || ack[0] != 0xAA || ack[1] != 0x00 || ack[2] != 0x06) {
        webServer.send(200, "application/json", "{\"ok\":false,\"msg\":\"Нет ответа каталога от STM32\",\"slots\":[]}");
        return;
    }

    // 3. Поочерёдно запрашиваем слоты командой [0xAA, 0xB1, 0x06]
    String json = "{\"ok\":true,\"slots\":[";
    const uint8_t cmdNext[3] = { 0xAA, 0xB1, 0x06 };
    uint8_t slotIdx = 0;

    while (slotIdx < 64) {
        Serial1.write(cmdNext, 3);

        // Читаем первые 3 байта: либо конец списка [0xAA, 0x00, 0x06], либо начало 17-байтового дескриптора
        uint8_t head[3] = {0};
        if (ReadSerial1Exact(head, 3, 400) != 3 || head[0] != 0xAA) {
            break;
        }
        if (head[1] == 0x00 && head[2] == 0x06) {
            break; // Достигнут конец списка слотов
        }

        // Дочитываем оставшиеся 14 байт 17-байтового дескриптора SlotDescriptor
        uint8_t tail[14] = {0};
        if (ReadSerial1Exact(tail, 14, 400) != 14) {
            break;
        }

        uint8_t makeCode = head[1];
        char modelStr[9] = {0};
        modelStr[0] = static_cast<char>(head[2]);
        memcpy(modelStr + 1, tail, 7);
        // Убираем хвостовые пробелы
        for (int k = 7; k >= 0; --k) {
            if (modelStr[k] == ' ' || modelStr[k] == '\0') modelStr[k] = '\0';
            else break;
        }

        uint32_t uid = (static_cast<uint32_t>(tail[7]) << 24) |
                       (static_cast<uint32_t>(tail[8]) << 16) |
                       (static_cast<uint32_t>(tail[9]) << 8)  |
                        static_cast<uint32_t>(tail[10]);

        if (slotIdx > 0) json += ",";
        char itemBuf[128];
        snprintf(itemBuf, sizeof(itemBuf),
                 "{\"idx\":%u,\"makeCode\":%u,\"model\":\"%s\",\"uid\":\"%08lX\"}",
                 slotIdx, makeCode, modelStr, (unsigned long)uid);
        json += itemBuf;
        slotIdx++;
    }

    json += "]}";

    const uint8_t exitCatalog[3] = { 0xAA, 0xFF, 0x06 }; 
    Serial1.write(exitCatalog, 3);
    
    webServer.send(200, "application/json", json);
}

void initWiFiAndWeb() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_PASS);

    uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < 6000) {
        delay(200);
    }

    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_AP);
        WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    }

    studioServer.begin();
    studioServer.setNoDelay(true);
    elmServer.begin();
    elmServer.setNoDelay(true);
    webServer.on("/api/cmd", HTTP_POST, handleApiCmd);
    webServer.on("/", handleWebRoot);
    webServer.on("/api/diag", handleApiDiag);

    // Загрузка нового файла весов model.bin через браузер (multipart/form-data)
    webServer.on(
        "/api/upload_model",
        HTTP_POST,
        []() {
            webServer.send(200, "application/json",
                           TinyDiagModel::loadedFromLittleFs
                               ? "{\"ok\":true,\"msg\":\"Модель успешно обновлена в LittleFS!\"}"
                               : "{\"ok\":false,\"msg\":\"Ошибка формата файла model.bin\"}");
        },
        []() {
            HTTPUpload& upload = webServer.upload();
            static std::vector<uint8_t> rxModel;
            if (upload.status == UPLOAD_FILE_START) {
                rxModel.clear();
                rxModel.reserve(16384);
            } else if (upload.status == UPLOAD_FILE_WRITE) {
                if (rxModel.size() + upload.currentSize <= 32768) {
                    rxModel.insert(rxModel.end(), upload.buf, upload.buf + upload.currentSize);
                }
            } else if (upload.status == UPLOAD_FILE_END) {
                if (TinyDiagModel::LoadWeightsFromBuffer(rxModel.data(), rxModel.size())) {
                    File f = LittleFS.open("/model.bin", "w");
                    if (f) {
                        f.write(rxModel.data(), rxModel.size());
                        f.close();
                    }
                }
                rxModel.clear();
            }
        }
    );

    webServer.on("/api/telemetry.csv", HTTP_GET, handleDownloadCsv);
    webServer.on("/api/clear_log", HTTP_POST, handleClearCsv);
    webServer.on("/api/toggle_log", HTTP_POST, handleToggleCsvRec);
    webServer.on("/api/slots", HTTP_GET, handleApiSlots);
    webServer.on("/api/set_mode", HTTP_POST, []() {
        bool nextMode = webServer.hasArg("car_mode") && (webServer.arg("car_mode") == "1");
        prefs.putBool("car_mode", nextMode);
        webServer.send(200, "application/json", "{\"ok\":true}");
        delay(250);
        ESP.restart();
    });

    webServer.begin();
    if (MDNS.begin("ecu-bridge")) {
        MDNS.addService("http", "tcp", 80);
        Serial.println("[mDNS] Started: http://ecu-bridge.local");
    }
}

// ============================================================================
// РЕЖИМ РАБОТЫ: ДОМАШНИЙ СТЕНД STM32 <-> СКАНЕР РЕАЛЬНОГО АВТО (ELM327 BLE 4.0)
// ============================================================================

NimBLEClient*                 pElmBleClient  = nullptr;
NimBLERemoteCharacteristic*   pElmWriteChar  = nullptr;
NimBLERemoteCharacteristic*   pElmNotifyChar = nullptr;
const NimBLEAdvertisedDevice* targetElmDev   = nullptr;

bool     elmScanFound     = false;
bool     elmClientReady   = false;
uint8_t  elmInitStep      = 0;
uint32_t lastElmConnectMs = 0;

const char* const ELM_INIT_CMDS[] = { "ATZ\r", "ATE0\r", "ATL0\r", "ATS1\r", "ATSP0\r" };
constexpr uint8_t ELM_INIT_COUNT  = 5;

void OnRemoteElmNotify(NimBLERemoteCharacteristic*, uint8_t* pData, size_t length, bool) {
    if (!bgPollActive || length == 0) return;

    for (size_t i = 0; i < length; ++i) {
        char c = static_cast<char>(pData[i]);
        if (c == '>') {
            bgLineBuf[bgLineLen] = '\0';
            if (elmInitStep < ELM_INIT_COUNT) {
                elmInitStep++; // Завершён очередной шаг AT-инициализации адаптера
            } else {
                ParseElmHexResponse(bgLineBuf, diagState);
                pollStep = (pollStep + 1) % POLL_CMD_COUNT;
                if (pollStep == 0) {
                    diagState.histRpm[diagState.histIdx]  = diagState.rpm;
                    diagState.histLoad[diagState.histIdx] = diagState.load;
                    diagState.histMap[diagState.histIdx]  = diagState.mapKpa;
                    diagState.histThr[diagState.histIdx]  = diagState.throttle;
                    diagState.histIdx = (diagState.histIdx + 1) % WINDOW_SIZE;
                    if (diagState.histCount < WINDOW_SIZE) diagState.histCount++;

                    RunTinyMlInference();
                }
            }
            bgPollActive = false;
            break;
        } else if (bgLineLen < static_cast<int>(sizeof(bgLineBuf)) - 1) {
            bgLineBuf[bgLineLen++] = c;
        }
    }
}

class ElmScanCallbacks : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* dev) override {
        bool hasObdUuid = dev->isAdvertisingService(NimBLEUUID(static_cast<uint16_t>(0xFFF0))) ||
                          dev->isAdvertisingService(NimBLEUUID(static_cast<uint16_t>(0xFFE0)));
        std::string name = dev->getName();
        bool hasObdName = (name.find("OBD") != std::string::npos) ||
                          (name.find("ELM") != std::string::npos) ||
                          (name.find("V-LINK") != std::string::npos) ||
                          (name.find("Viecar") != std::string::npos);

        if (hasObdUuid || hasObdName) {
            NimBLEDevice::getScan()->stop();
            targetElmDev = dev;
            elmScanFound = true;
        }
    }
};

bool ConnectToExternalElmBle() {
    if (!targetElmDev) return false;
    if (!pElmBleClient) {
        pElmBleClient = NimBLEDevice::createClient();
    }
    if (!pElmBleClient->connect(targetElmDev)) {
        targetElmDev = nullptr;
        elmScanFound = false;
        return false;
    }

    // Стандартные профили китайских ELM327 BLE: сервис 0xFFF0 (FFF1/FFF2) или 0xFFE0 (FFE1)
    NimBLERemoteService* pSvc = pElmBleClient->getService(NimBLEUUID(static_cast<uint16_t>(0xFFF0)));
    if (pSvc) {
        pElmNotifyChar = pSvc->getCharacteristic(NimBLEUUID(static_cast<uint16_t>(0xFFF1)));
        pElmWriteChar  = pSvc->getCharacteristic(NimBLEUUID(static_cast<uint16_t>(0xFFF2)));
    } else {
        pSvc = pElmBleClient->getService(NimBLEUUID(static_cast<uint16_t>(0xFFE0)));
        if (pSvc) {
            pElmNotifyChar = pSvc->getCharacteristic(NimBLEUUID(static_cast<uint16_t>(0xFFE1)));
            pElmWriteChar  = pElmNotifyChar;
        }
    }

    if (!pElmNotifyChar || !pElmWriteChar) {
        pElmBleClient->disconnect();
        targetElmDev = nullptr;
        elmScanFound = false;
        return false;
    }

    if (pElmNotifyChar->canNotify()) {
        pElmNotifyChar->subscribe(true, OnRemoteElmNotify);
    }

    elmInitStep = 0;
    pollStep = 0;
    bgPollActive = false;
    elmClientReady = true;
    bleConnected = true;
    return true;
}

void initBleElm327() {
    NimBLEDevice::init("ECU-Emulator-BLE");
    NimBLEDevice::setPower(ESP_PWR_LVL_P9); // Максимальная мощность передатчика
    NimBLEDevice::setMTU(128);

    pBleServer = NimBLEDevice::createServer();
    pBleServer->setCallbacks(new ElmBleServerCallbacks());

    NimBLEService* pService = pBleServer->createService(ELM_SERVICE_UUID);
    pBleNotifyChar = pService->createCharacteristic(
        ELM_CHAR_NOTIFY_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
    );

    NimBLECharacteristic* pWriteChar = pService->createCharacteristic(
        ELM_CHAR_WRITE_UUID,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
    );
    pWriteChar->setCallbacks(new ElmBleWriteCallbacks());

    pService->start();

    // Формируем корректный рекламный пакет для NimBLE 2.x (Имя + 16-битный UUID FFF0)
    NimBLEAdvertisementData advData;
    advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
    advData.setName("ECU-Emulator-BLE");
    advData.addServiceUUID(ELM_SERVICE_UUID);

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->setAdvertisementData(advData);
    pAdv->start();
}

void initLoRa433() {
    loraSpi.begin(LORA_SCK_PIN, LORA_MISO_PIN, LORA_MOSI_PIN, LORA_NSS_PIN);
    int state = radio.begin(433.0, 125.0, 9, 7, 0x12, 17);
    if (state == RADIOLIB_ERR_NONE) {
        radio.setDio1Action(onLoraDio1);
        radio.startReceive();
        loraReady = true;
    }
}

void initTinyMlStorage() {
    TinyDiagModel::LoadDefaultWeights();
    if (!LittleFS.begin(true)) {
        Serial.println("[LittleFS] Mount failed, using built-in model");
        return;
    }
    if (LittleFS.exists("/model.bin")) {
        File f = LittleFS.open("/model.bin", "r");
        if (f && f.size() > 0 && f.size() <= 32768) {
            std::vector<uint8_t> buf(f.size());
            f.read(buf.data(), buf.size());
            if (TinyDiagModel::LoadWeightsFromBuffer(buf.data(), buf.size())) {
                Serial.println("[TinyML] Loaded custom /model.bin from LittleFS");
            }
        }
        if (f) f.close();
    }
}

void setup() {
    Serial.begin(115200);
    Serial1.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
    txGuard.begin();

    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, LOW);
    delay(50);
    initTinyMlStorage();
    u8g2.begin();
    updateOledDisplay();
    prefs.begin("ecu_bridge", false);
    realCarMode = prefs.getBool("car_mode", false);

    initWiFiAndWeb();
    if (realCarMode) {
      NimBLEDevice::init("ECU-AI-Scanner");
      NimBLEScan* pScan = NimBLEDevice::getScan();
      pScan->setScanCallbacks(new ElmScanCallbacks(), false);
      pScan->setActiveScan(true);
      pScan->start(10, false);
    } else {
      initBleElm327();
    }
    initLoRa433();

    updateOledDisplay();
}

void loop() {
    webServer.handleClient();
    bool externalBusy = (studioClient && studioClient.connected()) ||
                        (elmClient && elmClient.connected()) ||
                        bleConnected;
    // 1. Клиент ECU Emulator Studio (TCP :8888 -> кольцевой буфер)
    if (studioServer.hasClient()) {
        if (studioClient && studioClient.connected()) studioClient.stop();
        studioClient = studioServer.available();
        studioClient.setNoDelay(true);
    }
    if (studioClient && studioClient.connected() && studioClient.available()) {
        uint8_t buf[128];
        int len = studioClient.read(buf, sizeof(buf));
        if (len > 0) {
            txGuard.enqueue(TxSource::StudioTcp, buf, len);
        }
    }

    // 2. Клиент Wi-Fi ELM327 (TCP :35000 -> кольцевой буфер с антиспамом)
    if (elmServer.hasClient()) {
        if (elmClient && elmClient.connected()) elmClient.stop();
        elmClient = elmServer.available();
        elmClient.setNoDelay(true);
    }
    if (elmClient && elmClient.connected() && elmClient.available()) {
        uint8_t buf[128];
        int len = elmClient.read(buf, sizeof(buf));
        if (len > 0) {
            txGuard.enqueue(TxSource::ElmWifi, buf, len);
        }
    }

    // 2.1. ЕДИНЫЙ ДИСПЕТЧЕР ОТПРАВКИ ИЗ КОЛЬЦЕВОГО БУФЕРА В STM32 (Serial1)
    TxFrame outFrame;
    while (Serial1.availableForWrite() >= 64 && txGuard.pop(outFrame)) {
        bgPollActive = false;
        if (outFrame.source == TxSource::StudioTcp) {
            currentRoute = ActiveRoute::Studio;
        } else if (outFrame.source == TxSource::ElmBle || outFrame.source == TxSource::ElmWifi) {
            currentRoute = ActiveRoute::Elm327;
        }
        Serial1.write(outFrame.data, outFrame.len);
    }

  // 3. Опросник OBD-II (либо реальный ELM327 BLE в авто, либо STM32 на стенде)
  if (realCarMode) {
      if (pElmBleClient && !pElmBleClient->isConnected()) {
          elmClientReady = false;
          bleConnected = false;
          diagState.hasLink = false;
      }

      if (!elmClientReady) {
          if (elmScanFound) {
              ConnectToExternalElmBle();
          } else if (!NimBLEDevice::getScan()->isScanning() && (millis() - lastElmConnectMs >= 4000)) {
              lastElmConnectMs = millis();
              NimBLEDevice::getScan()->start(8, false);
          }
      } else {
          if (!bgPollActive && (millis() - lastPollMs >= 160)) {
              lastPollMs = millis();
              bgPollActive = true;
              bgLineLen = 0;

              const char* cmdToSend = (elmInitStep < ELM_INIT_COUNT)
                  ? ELM_INIT_CMDS[elmInitStep]
                  : POLL_COMMANDS[pollStep];

              pElmWriteChar->writeValue(reinterpret_cast<const uint8_t*>(cmdToSend), strlen(cmdToSend), false);
          }
          if (bgPollActive && (millis() - lastPollMs >= 850)) {
              // Таймаут ответа от реального ЭБУ автомобиля
              bgPollActive = false;
              if (elmInitStep < ELM_INIT_COUNT) elmInitStep++;
              else pollStep = (pollStep + 1) % POLL_CMD_COUNT;
          }
      }
  } else {
    // Оптимальный интервал опроса стенда STM32 на 115200 бод (35 мс)
        if (!externalBusy && !bgPollActive && (millis() - lastPollMs >= 35)) {
            lastPollMs = millis();
            bgPollActive = true;
            bgLineLen = 0;
            currentRoute = ActiveRoute::Elm327;
            while (Serial1.available()) Serial1.read(); // Чистим возможный мусор перед новым запросом
            Serial1.print('~');
            Serial1.print(POLL_COMMANDS[pollStep]);
        }
        if (bgPollActive && (millis() - lastPollMs >= 150)) {
            bgPollActive = false;
            pollStep = (pollStep + 1) % POLL_CMD_COUNT;
        }
  }

    // 4. Приём байтов от STM32 (Serial1)
    if (Serial1.available()) {
        uint8_t rxBuf[128];
        int rxLen = Serial1.read(rxBuf, sizeof(rxBuf));
        if (rxLen > 0) {
            if (bgPollActive && !externalBusy) {
                for (int i = 0; i < rxLen; ++i) {
                    char c = static_cast<char>(rxBuf[i]);
                    if (c == '>') {
                        bgLineBuf[bgLineLen] = '\0';
                        ParseElmHexResponse(bgLineBuf, diagState);
                        bgPollActive = false;
                        pollStep = (pollStep + 1) % POLL_CMD_COUNT;

                        // В конце полного круга опроса обновляем окно и запускаем нейросеть
                        if (pollStep == 0) {
                            diagState.histRpm[diagState.histIdx]  = diagState.rpm;
                            diagState.histLoad[diagState.histIdx] = diagState.load;
                            diagState.histMap[diagState.histIdx]  = diagState.mapKpa;
                            diagState.histThr[diagState.histIdx]  = diagState.throttle;
                            diagState.histIdx = (diagState.histIdx + 1) % WINDOW_SIZE;
                            if (diagState.histCount < WINDOW_SIZE) diagState.histCount++;

                            RunTinyMlInference();
                        }
                        break;
                    } else if (bgLineLen < static_cast<int>(sizeof(bgLineBuf)) - 1) {
                        bgLineBuf[bgLineLen++] = c;
                    }
                }
            } else if (currentRoute == ActiveRoute::Studio && studioClient && studioClient.connected()) {
                studioClient.write(rxBuf, rxLen);
            } else {
                // Проверяем, не сработал ли антиспам на стороне STM32F401
                if (rxLen >= 4 && (memmem(rxBuf, rxLen, "BUSY", 4) != nullptr ||
                                   memmem(rxBuf, rxLen, "BUFFER FULL", 11) != nullptr)) {
                    // Увеличиваем счётчик срабатываний защиты (или логируем в Serial)
                    Serial.println("[SHIELD] STM32 UART Rate Limit triggered (BUSY)");
                }
                // ======================

                if (elmClient && elmClient.connected()) {
                    elmClient.write(rxBuf, rxLen);
                }
                if (bleConnected && pBleNotifyChar) {
                    int offset = 0;
                    while (offset < rxLen) {
                        int chunk = min(20, rxLen - offset);
                        pBleNotifyChar->setValue(rxBuf + offset, chunk);
                        pBleNotifyChar->notify();
                        offset += chunk;
                        delay(4);
                    }
                }
            }
        }
    }

    // 5. Приём команд радиопульта LoRa 433 МГц
    if (loraReady && loraPacketFlag) {
        loraPacketFlag = false;
        uint8_t loraBuf[16] = {0};
        size_t pktLen = radio.getPacketLength();
        if (pktLen > 0 && pktLen <= sizeof(loraBuf)) {
            int state = radio.readData(loraBuf, pktLen);
            if (state == RADIOLIB_ERR_NONE) {
                if (txGuard.enqueue(TxSource::LoRaRf, loraBuf, pktLen)) {
                    loraRxCount++;
                    char hexTag[12];
                    snprintf(hexTag, sizeof(hexTag), "%02X:%02X", loraBuf[1], loraBuf[2]);
                    lastLoraCmd = hexTag;
                }
            }
        }
        radio.startReceive();
    }

    // 6. Обновление OLED-дисплея каждые 500 мс
    if (millis() - lastOledMs >= 500) {
        lastOledMs = millis();
        updateOledDisplay();
    }
        // 7. Запись телеметрии в "чёрный ящик" (1 раз/сек в RAM, сброс во Flash раз в 15 сек)
    if (millis() - lastLogSampleMs >= 1000) {
        lastLogSampleMs = millis();
        appendTelemetrySample();
    }
    if (millis() - lastLogFlushMs >= 15000) {
        lastLogFlushMs = millis();
        flushTelemetryLogToFlash();
    }
}