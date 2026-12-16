#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <U8g2lib.h>
#include <RadioLib.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include "model_data.h"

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
constexpr uint32_t STM32_BAUD = 115200;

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
#define ELM_SERVICE_UUID        "0000fff0-0000-1000-8000-00805f9b34fb"
#define ELM_CHAR_NOTIFY_UUID    "0000fff1-0000-1000-8000-00805f9b34fb"
#define ELM_CHAR_WRITE_UUID     "0000fff2-0000-1000-8000-00805f9b34fb"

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

volatile bool loraPacketFlag = false;
void IRAM_ATTR onLoraDio1() {
    loraPacketFlag = true;
}

// ============================================================================
// 5. ФОНОВЫЙ СБОРЩИК ДАННЫХ С STM32 И ДВИЖОК TINYML
// ============================================================================
constexpr int WINDOW_SIZE = 8;

struct DiagTelemetry {
    // Текущие физические значения PID
    float load        = 24.0f;
    float ect         = 90.0f;
    float stft1       = 0.0f;
    float ltft1       = 0.0f;
    float fuelPress   = 360.0f;
    float mapKpa      = 33.0f;
    float rpm         = 760.0f;
    float speed       = 0.0f;
    float timing      = 6.5f;
    float iat         = 32.0f;
    float maf         = 2.7f;
    float throttle    = 12.5f;
    // Параметры Service 05
    float s05O2Vmin     = 0.10f;
    float s05O2SwTime   = 72.0f;
    float histThr[WINDOW_SIZE] = {12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f};

    // Параметры Service 06
    float s06MisfireMax = 0.0f;
    float s06CatRatio   = 0.35f;

    // Коды ошибок Service 03
    char  dtcListStr[96] = "Нет активных DTC";

    // Скользящее окно для расчёта средних и пульсаций
    float histRpm[WINDOW_SIZE]  = {760, 760, 760, 760, 760, 760, 760, 760};
    float histLoad[WINDOW_SIZE] = {24, 24, 24, 24, 24, 24, 24, 24};
    float histMap[WINDOW_SIZE]  = {33, 33, 33, 33, 33, 33, 33, 33};
    int   histIdx   = 0;
    int   histCount = 0;

    // Результат работы нейросети
    int   bestClass = 0;
    float probs[TinyDiagModel::NUM_CLASSES] = {1.0f};
    uint32_t lastUpdateMs = 0;
    bool  hasLink = false;
};

DiagTelemetry diagState;

const char* const POLL_COMMANDS[] = {
    "01 04\r", "01 05\r", "01 06\r", "01 07\r",
    "01 0A\r", "01 0B\r", "01 0C\r", "01 0D\r",
    "01 0E\r", "01 0F\r", "01 10\r", "01 11\r",
    "06 A2\r", "06 A3\r", "06 21\r", "03\r",
    "05 07 01\r", "05 05 01\r", "03\r"
};
constexpr int POLL_CMD_COUNT = sizeof(POLL_COMMANDS) / sizeof(POLL_COMMANDS[0]);
int      pollStep       = 0;
uint32_t lastPollMs     = 0;
bool     bgPollActive   = false;
char     bgLineBuf[192] = {0};
int      bgLineLen      = 0;

void DecodeDtcWord(uint16_t w, char out[6]) {
    const char sysChars[4] = {'P', 'C', 'B', 'U'};
    out[0] = sysChars[(w >> 14) & 0x03];
    snprintf(out + 1, 5, "%01X%01X%01X%01X", (w >> 12) & 0x03, (w >> 8) & 0x0F, (w >> 4) & 0x0F, w & 0x0F);
}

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

    float features[TinyDiagModel::INPUT_DIM] = {
    loadSum / n, diagState.ect, diagState.stft1, diagState.ltft1, diagState.fuelPress,
    mapSum / n, rpmSum / n, diagState.speed, diagState.timing, diagState.iat,
    diagState.maf, thrSum / n,
    (n > 1) ? (rpmMax - rpmMin) : 12.0f,
    (n > 1) ? (loadMax - loadMin) : 1.0f,
    (n > 1) ? (mapMax - mapMin) : 1.0f,
    (n > 1) ? (thrMax - thrMin) : 0.2f,
    diagState.s06MisfireMax, diagState.s06CatRatio,
    diagState.s05O2Vmin, diagState.s05O2SwTime
    };


    diagState.bestClass = TinyDiagModel::Predict(features, diagState.probs);
    diagState.lastUpdateMs = millis();
    diagState.hasLink = true;
}

void ParseElmHexResponse(const char* resp) {
    // Преобразуем ASCII HEX строку ("41 0C 0B 68") в массив байт
    uint8_t bytes[48] = {0};
    int bCount = 0;

    const char* p = resp;
    while (*p && bCount < 48) {
        while (*p == ' ' || *p == '\r' || *p == '\n' || *p == '>') p++;
        if (!*p) break;

        // Пропускаем префиксы строк ISO-TP вида "0:", "1:", "2:"
        if ((p[0] >= '0' && p[0] <= '9') && p[1] == ':') {
            p += 2;
            continue;
        }

        char* endPtr = nullptr;
        long val = strtol(p, &endPtr, 16);
        if (endPtr == p) {
            // Не HEX-токен (например, "NO DATA" или "014") — пропускаем до пробела
            while (*p && *p != ' ' && *p != '\r' && *p != '\n') p++;
            continue;
        }
        if (endPtr - p == 2) {
            bytes[bCount++] = static_cast<uint8_t>(val & 0xFF);
        }
        p = endPtr;
    }

    if (bCount < 2) return;

    // Ответ Service 01 (0x41)
    if (bytes[0] == 0x41 && bCount >= 3) {
        uint8_t pid = bytes[1];
        uint8_t A = bytes[2];
        uint8_t B = (bCount >= 4) ? bytes[3] : 0;

        switch (pid) {
            case 0x04: diagState.load = (A * 100.0f) / 255.0f; break;
            case 0x05: diagState.ect = static_cast<float>(A) - 40.0f; break;
            case 0x06: diagState.stft1 = ((static_cast<float>(A) - 128.0f) * 100.0f) / 128.0f; break;
            case 0x07: diagState.ltft1 = ((static_cast<float>(A) - 128.0f) * 100.0f) / 128.0f; break;
            case 0x0A: diagState.fuelPress = static_cast<float>(A) * 3.0f; break;
            case 0x0B: diagState.mapKpa = static_cast<float>(A); break;
            case 0x0C: diagState.rpm = ((static_cast<uint16_t>(A) << 8) | B) / 4.0f; break;
            case 0x0D: diagState.speed = static_cast<float>(A); break;
            case 0x0E: diagState.timing = (static_cast<float>(A) / 2.0f) - 64.0f; break;
            case 0x0F: diagState.iat = static_cast<float>(A) - 40.0f; break;
            case 0x10: diagState.maf = ((static_cast<uint16_t>(A) << 8) | B) / 100.0f; break;
            case 0x11: diagState.throttle = (A * 100.0f) / 255.0f; break;
            default: break;
        }
    }
    // Ответ Service 05 (0x45): [0x45, TID, O2SensorID, RawVal]
    else if (bytes[0] == 0x45 && bCount >= 4) {
        uint8_t tid = bytes[1];
        uint8_t raw = bytes[3];
        if (tid == 0x07) {
            diagState.s05O2Vmin = raw * 0.005f;
        } else if (tid == 0x05) {
            diagState.s05O2SwTime = raw * 4.0f;
        }
    }
    // Ответ Service 06 (0x46): [0x46, MID, TID, UASID, ValHi, ValLo, MinHi, MinLo, MaxHi, MaxLo]
    else if (bytes[0] == 0x46 && bCount >= 10) {
        uint8_t mid = bytes[1];
        uint16_t val = (static_cast<uint16_t>(bytes[4]) << 8) | bytes[5];
        uint16_t maxLim = (static_cast<uint16_t>(bytes[8]) << 8) | bytes[9];

        if (mid >= 0xA2 && mid <= 0xA5) {
            if (mid == 0xA2) diagState.s06MisfireMax = static_cast<float>(val);
            else if (val > diagState.s06MisfireMax) diagState.s06MisfireMax = static_cast<float>(val);
        } else if (mid == 0x21 && maxLim > 0) {
            diagState.s06CatRatio = static_cast<float>(val) / static_cast<float>(maxLim);
        }
    }
        // Ответ Service 03 (0x43): [0x43, Count, DTC1_Hi, DTC1_Lo, ...]
    else if (bytes[0] == 0x43 && bCount >= 2) {
        uint8_t cnt = bytes[1];
        if (cnt == 0) {
            strcpy(diagState.dtcListStr, "Нет активных DTC");
        } else {
            diagState.dtcListStr[0] = '\0';
            for (uint8_t i = 0; i < cnt && (2 + i * 2 + 1) < bCount; ++i) {
                uint16_t w = (static_cast<uint16_t>(bytes[2 + i * 2]) << 8) | bytes[2 + i * 2 + 1];
                char code[6];
                DecodeDtcWord(w, code);
                if (i > 0) strncat(diagState.dtcListStr, ", ", sizeof(diagState.dtcListStr) - strlen(diagState.dtcListStr) - 1);
                strncat(diagState.dtcListStr, code, sizeof(diagState.dtcListStr) - strlen(diagState.dtcListStr) - 1);
            }
        }
    }
}

// ============================================================================
// 6. ВЕБ-СТРАНИЦА ДИАГНОСТИКИ (HTML + JS В FLASH)
// ============================================================================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ECU AI Diagnostics — RF-Bridge</title>
<style>
  body { font-family: system-ui, -apple-system, sans-serif; background: #0f172a; color: #f8fafc; margin: 0; padding: 16px; }
  .wrap { max-width: 820px; margin: 0 auto; }
  .card { background: #1e293b; border: 1px solid #334155; border-radius: 12px; padding: 16px; margin-bottom: 14px; }
  .verdict-ok { border-color: #22c55e; background: rgba(34, 197, 94, 0.12); }
  .verdict-fault { border-color: #ef4444; background: rgba(239, 68, 68, 0.14); }
  h1 { font-size: 18px; margin: 0 0 12px 0; color: #38bdf8; display: flex; justify-content: space-between; }
  .verdict-title { font-size: 20px; font-weight: 800; margin-bottom: 6px; }
  .sub { font-size: 13px; color: #94a3b8; }
  .bar-row { margin: 8px 0; }
  .bar-label { display: flex; justify-content: space-between; font-size: 13px; margin-bottom: 3px; }
  .bar-bg { background: #0f172a; height: 8px; border-radius: 4px; overflow: hidden; }
  .bar-fill { height: 100%; background: #38bdf8; transition: width 0.25s; }
  .bar-fill.top { background: #22c55e; }
  .bar-fill.fault { background: #ef4444; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 10px; }
  .tile { background: #0f172a; border: 1px solid #334155; border-radius: 8px; padding: 10px; }
  .tile-name { font-size: 11px; color: #94a3b8; }
  .tile-val { font-size: 16px; font-weight: 700; font-family: monospace; margin-top: 3px; }
</style>
</head>
<body>
<div class="wrap">
  <h1><span>🧠 TinyML Автодиагностика ЭБУ</span><span id="linkState" class="sub">Ожидание STM32...</span></h1>
  <div id="verdictCard" class="card">
    <div id="verdictText" class="verdict-title">Анализ потока данных...</div>
    <div id="dtcText" class="sub">DTC: —</div>
  </div>
  <div class="card">
    <div class="sub" style="margin-bottom:8px; font-weight:700;">Вероятности состояний (TinyML MLP)</div>
    <div id="probsBox"></div>
  </div>
  <div class="card">
    <div class="sub" style="margin-bottom:10px; font-weight:700;">Живые параметры двигателя (OBD-II)</div>
    <div id="pidsGrid" class="grid"></div>
  </div>
</div>
<script>
const LABELS = [
  "Норма (Двигатель исправен)",
  "Пропуски зажигания / отказ свечи",
  "Подсос воздуха (Бедная смесь)",
  "Перелив топлива / форсунка",
  "Неисправность ДМРВ (MAF)",
  "Деградация катализатора",
  "Неисправность лямбда-зонда B1S1",
  "Неисправность термостата / перегрев",
  "Падение давления топлива"
];
async function pollApi() {
  try {
    const r = await fetch('/api/diag');
    const d = await r.json();
    document.getElementById('linkState').textContent = d.hasLink ? '● STM32 ONLINE' : '○ Опрос STM32...';
    const vc = document.getElementById('verdictCard');
    vc.className = 'card ' + (d.bestClass === 0 ? 'verdict-ok' : 'verdict-fault');
    const conf = (d.probs[d.bestClass] * 100).toFixed(1);
    document.getElementById('verdictText').textContent = `${LABELS[d.bestClass]} (${conf}%)`;
    document.getElementById('dtcText').textContent = `Активные ошибки (Service 03): ${d.dtcs}`;

    let probsHtml = '';
    for (let i = 0; i < LABELS.length; i++) {
      const pct = (d.probs[i] * 100).toFixed(1);
      const cls = (i === d.bestClass) ? (i === 0 ? 'top' : 'fault') : '';
      probsHtml += `<div class="bar-row"><div class="bar-label"><span>${LABELS[i]}</span><b>${pct}%</b></div><div class="bar-bg"><div class="bar-fill ${cls}" style="width:${pct}%"></div></div></div>`;
    }
    document.getElementById('probsBox').innerHTML = probsHtml;

    const p = d.pids;
    const tiles = [
      ['Обороты (0x0C)', `${p.rpm.toFixed(0)} об/мин`],
      ['Нагрузка (0x04)', `${p.load.toFixed(1)} %`],
      ['Темп. ОЖ (0x05)', `${p.ect.toFixed(0)} °C`],
      ['STFT B1 (0x06)', `${p.stft1.toFixed(1)} %`],
      ['LTFT B1 (0x07)', `${p.ltft1.toFixed(1)} %`],
      ['Давл. топл. (0x0A)', `${p.fuelPress.toFixed(0)} кПа`],
      ['MAP впуск (0x0B)', `${p.mapKpa.toFixed(0)} кПа`],
      ['Скорость (0x0D)', `${p.speed.toFixed(0)} км/ч`],
      ['УОЗ (0x0E)', `${p.timing.toFixed(1)} °`],
      ['MAF воздух (0x10)', `${p.maf.toFixed(2)} г/с`],
      ['Дроссель (0x11)', `${p.throttle.toFixed(1)} %`],
      ['Пропуски S06', `${p.misfire.toFixed(0)} шт.`]
    ];
    document.getElementById('pidsGrid').innerHTML = tiles.map(([n, v]) =>
      `<div class="tile"><div class="tile-name">${n}</div><div class="tile-val">${v}</div></div>`
    ).join('');
  } catch (e) {}
}
setInterval(pollApi, 600);
pollApi();
</script>
</body>
</html>
)rawliteral";

void handleWebRoot() {
    webServer.send_P(200, "text/html", INDEX_HTML);
}

void handleApiDiag() {
    char jsonBuf[1024];
    snprintf(
        jsonBuf, sizeof(jsonBuf),
        "{\"hasLink\":%s,\"bestClass\":%d,\"dtcs\":\"%s\","
        "\"probs\":[%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f],"
        "\"pids\":{\"rpm\":%.1f,\"load\":%.1f,\"ect\":%.1f,\"stft1\":%.1f,\"ltft1\":%.1f,"
        "\"fuelPress\":%.1f,\"mapKpa\":%.1f,\"speed\":%.1f,\"timing\":%.1f,\"maf\":%.2f,"
        "\"throttle\":%.1f,\"misfire\":%.0f}}",
        diagState.hasLink ? "true" : "false",
        diagState.bestClass,
        diagState.dtcListStr,
        diagState.probs[0], diagState.probs[1], diagState.probs[2],
        diagState.probs[3], diagState.probs[4], diagState.probs[5],
        diagState.probs[6], diagState.probs[7], diagState.probs[8],
        diagState.probs[9], diagState.probs[10], diagState.probs[11],
        diagState.probs[12], diagState.probs[13], diagState.probs[14],
        diagState.probs[15], diagState.probs[16], diagState.probs[17],
        diagState.rpm, diagState.load, diagState.ect, diagState.stft1, diagState.ltft1,
        diagState.fuelPress, diagState.mapKpa, diagState.speed, diagState.timing, diagState.maf,
        diagState.throttle, diagState.s06MisfireMax
    );
    webServer.send(200, "application/json", jsonBuf);
}

// ============================================================================
// 7. КОЛЛБЭКИ BLE, OLED, WI-FI И LORA
// ============================================================================
class ElmBleServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo&) override { bleConnected = true; }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        bleConnected = false;
        NimBLEDevice::startAdvertising();
    }
};

class ElmBleWriteCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar, NimBLEConnInfo&) override {
        std::string rxVal = pChar->getValue();
        if (!rxVal.empty()) {
            bgPollActive = false;
            currentRoute = ActiveRoute::Elm327;
            Serial1.write(reinterpret_cast<const uint8_t*>(rxVal.data()), rxVal.size());
        }
    }
};

void updateOledDisplay() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tf);
    u8g2.drawStr(0, 10, "ECU RF-Bridge + AI");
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

    char loraLine[32];
    snprintf(loraLine, sizeof(loraLine), "LoRa:%s #%lu %s",
             loraReady ? "OK" : "ERR",
             (unsigned long)loraRxCount,
             lastLoraCmd.c_str());
    u8g2.drawStr(0, 56, loraLine);
    u8g2.sendBuffer();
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

    webServer.on("/", handleWebRoot);
    webServer.on("/api/diag", handleApiDiag);
    webServer.begin();
}

void initBleElm327() {
    NimBLEDevice::init("ECU-Emulator-BLE");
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

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(ELM_SERVICE_UUID);
    pAdv->setName("ECU-Emulator-BLE");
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

void setup() {
    Serial.begin(115200);
    Serial1.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);

    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, LOW);
    delay(50);

    u8g2.begin();
    updateOledDisplay();

    initWiFiAndWeb();
    initBleElm327();
    initLoRa433();

    updateOledDisplay();
}

void loop() {
    webServer.handleClient();

    // 1. Клиент ECU Emulator Studio (TCP :8888 -> Serial1)
    if (studioServer.hasClient()) {
        if (studioClient && studioClient.connected()) studioClient.stop();
        studioClient = studioServer.available();
        studioClient.setNoDelay(true);
    }
    if (studioClient && studioClient.connected() && studioClient.available()) {
        uint8_t buf[128];
        int len = studioClient.read(buf, sizeof(buf));
        if (len > 0) {
            bgPollActive = false;
            currentRoute = ActiveRoute::Studio;
            Serial1.write(buf, len);
        }
    }

    // 2. Клиент Wi-Fi ELM327 (TCP :35000 -> Serial1)
    if (elmServer.hasClient()) {
        if (elmClient && elmClient.connected()) elmClient.stop();
        elmClient = elmServer.available();
        elmClient.setNoDelay(true);
    }
    if (elmClient && elmClient.connected() && elmClient.available()) {
        uint8_t buf[128];
        int len = elmClient.read(buf, sizeof(buf));
        if (len > 0) {
            bgPollActive = false;
            currentRoute = ActiveRoute::Elm327;
            Serial1.write(buf, len);
        }
    }

    // 3. Фоновый опросник STM32 для TinyML (когда внешние сканеры и студия не занимают шину)
    bool externalBusy = (studioClient && studioClient.connected()) ||
                        (elmClient && elmClient.connected()) ||
                        bleConnected;

    if (!externalBusy && !bgPollActive && (millis() - lastPollMs >= 120)) {
        lastPollMs = millis();
        bgPollActive = true;
        bgLineLen = 0;
        currentRoute = ActiveRoute::Elm327;
        Serial1.print(POLL_COMMANDS[pollStep]);
    }
    if (bgPollActive && (millis() - lastPollMs >= 350)) {
        // Таймаут ожидания ответа от STM32
        bgPollActive = false;
        pollStep = (pollStep + 1) % POLL_CMD_COUNT;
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
                        ParseElmHexResponse(bgLineBuf);
                        bgPollActive = false;
                        pollStep = (pollStep + 1) % POLL_CMD_COUNT;

                        // В конце полного круга опроса обновляем окно и запускаем нейросеть
                        if (pollStep == 0) {
                            diagState.histRpm[diagState.histIdx]  = diagState.rpm;
                            diagState.histLoad[diagState.histIdx] = diagState.load;
                            diagState.histMap[diagState.histIdx]  = diagState.mapKpa;
                            diagState.histIdx = (diagState.histIdx + 1) % WINDOW_SIZE;
                            diagState.histThr[diagState.histIdx] = diagState.throttle;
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
                loraRxCount++;
                char hexTag[12];
                snprintf(hexTag, sizeof(hexTag), "%02X:%02X", loraBuf[1], loraBuf[2]);
                lastLoraCmd = hexTag;
                Serial1.write(loraBuf, pktLen);
            }
        }
        radio.startReceive();
    }

    // 6. Обновление OLED-дисплея каждые 500 мс
    if (millis() - lastOledMs >= 500) {
        lastOledMs = millis();
        updateOledDisplay();
    }
}


