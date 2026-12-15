#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <U8g2lib.h>
#include <RadioLib.h>

// ============================================================================
// 1. НАСТРОЙКИ WI-FI И UART ДЛЯ СВЯЗИ С STM32
// ============================================================================
const char* WIFI_STA_SSID = "YOUR_ROUTER_SSID";     // Укажи имя своего роутера
const char* WIFI_STA_PASS = "YOUR_ROUTER_PASSWORD"; // Укажи пароль своего роутера

const char* WIFI_AP_SSID  = "ECU-Emulator-WiFi";    // Резервная точка доступа (IP: 192.168.4.1)
const char* WIFI_AP_PASS  = "12345678";

constexpr uint16_t TCP_PORT_STUDIO = 8888;          // Мост для ECU Emulator Studio (0xAA..0x06)
constexpr uint16_t TCP_PORT_ELM327 = 35000;         // Стандартный Wi-Fi ELM327

// Пины UART связи с STM32 (GPIO47 -> PB6 TX STM32, GPIO48 -> PB7 RX STM32)
constexpr int STM32_RX_PIN  = 47;
constexpr int STM32_TX_PIN  = 48;
constexpr uint32_t STM32_BAUD = 115200;

// ============================================================================
// 2. ПИНЫ ПЕРИФЕРИИ HELTEC WIFI LORA 32 V3 (HTIT-WB32LAF)
// ============================================================================
constexpr int VEXT_CTRL_PIN = 36; // Управление питанием OLED (LOW = Вкл)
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
// 3. BLE GATT ELM327 (стандартный профиль FFF0 / FFF1 / FFF2)
// ============================================================================
#define ELM_SERVICE_UUID        "0000fff0-0000-1000-8000-00805f9b34fb"
#define ELM_CHAR_NOTIFY_UUID    "0000fff1-0000-1000-8000-00805f9b34fb"
#define ELM_CHAR_WRITE_UUID     "0000fff2-0000-1000-8000-00805f9b34fb"

BLEServer*         pBleServer     = nullptr;
BLECharacteristic* pBleNotifyChar = nullptr;
bool               bleConnected   = false;

// ============================================================================
// 4. WI-FI TCP СЕРВЕРЫ И СОСТОЯНИЕ МОСТА
// ============================================================================
WiFiServer studioServer(TCP_PORT_STUDIO);
WiFiServer elmServer(TCP_PORT_ELM327);
WiFiClient studioClient;
WiFiClient elmClient;

enum class ActiveRoute : uint8_t {
    Elm327 = 0, // Ответы STM32 уходят в BLE и Wi-Fi :35000
    Studio = 1  // Ответы STM32 уходят в ECU Emulator Studio (:8888)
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

class ElmBleServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer*) override { bleConnected = true; }
    void onDisconnect(BLEServer* s) override {
        bleConnected = false;
        s->getAdvertising()->start();
    }
};

class ElmBleWriteCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pChar) override {
        std::string rxVal = pChar->getValue();
        if (!rxVal.empty()) {
            currentRoute = ActiveRoute::Elm327;
            Serial1.write(reinterpret_cast<const uint8_t*>(rxVal.data()), rxVal.size());
        }
    }
};

void updateOledDisplay() {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_tf);

    u8g2.drawStr(0, 10, "ECU RF-Bridge v1.0");
    u8g2.drawHLine(0, 13, 128);

    // Строка Wi-Fi / IP
    String ipStr = (WiFi.getMode() == WIFI_AP)
        ? ("AP: " + WiFi.softAPIP().toString())
        : ("IP: " + WiFi.localIP().toString());
    u8g2.drawStr(0, 26, ipStr.c_str());

    // Строка клиентов (Studio :8888 / ELM :35000 / BLE)
    char clientLine[32];
    snprintf(clientLine, sizeof(clientLine), "STU:%c ELM:%c BLE:%c",
             (studioClient && studioClient.connected()) ? 'Y' : '-',
             (elmClient && elmClient.connected()) ? 'Y' : '-',
             bleConnected ? 'Y' : '-');
    u8g2.drawStr(0, 40, clientLine);

    // Строка LoRa 433 MHz
    char loraLine[32];
    snprintf(loraLine, sizeof(loraLine), "LoRa:%s #%lu %s",
             loraReady ? "OK" : "ERR",
             (unsigned long)loraRxCount,
             lastLoraCmd.c_str());
    u8g2.drawStr(0, 56, loraLine);

    u8g2.sendBuffer();
}

void initWiFi() {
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
        Serial.print("[WiFi] AP Mode IP: ");
        Serial.println(WiFi.softAPIP());
    } else {
        Serial.print("[WiFi] STA Connected IP: ");
        Serial.println(WiFi.localIP());
    }

    studioServer.begin();
    studioServer.setNoDelay(true);
    elmServer.begin();
    elmServer.setNoDelay(true);
}

void initBleElm327() {
    BLEDevice::init("ECU-Emulator-BLE");
    pBleServer = BLEDevice::createServer();
    pBleServer->setCallbacks(new ElmBleServerCallbacks());

    BLEService* pService = pBleServer->createService(ELM_SERVICE_UUID);
    pBleNotifyChar = pService->createCharacteristic(
        ELM_CHAR_NOTIFY_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pBleNotifyChar->addDescriptor(new BLE2902());

    BLECharacteristic* pWriteChar = pService->createCharacteristic(
        ELM_CHAR_WRITE_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
    );
    pWriteChar->setCallbacks(new ElmBleWriteCallbacks());

    pService->start();
    BLEAdvertising* pAdv = BLEDevice::getAdvertising();
    pAdv->addServiceUUID(ELM_SERVICE_UUID);
    pAdv->start();
}

void initLoRa433() {
    loraSpi.begin(LORA_SCK_PIN, LORA_MISO_PIN, LORA_MOSI_PIN, LORA_NSS_PIN);
    // Частота 433.0 МГц, полоса 125 кГц, SF9, CR 4/7, SyncWord 0x12, мощность 17 дБм
    int state = radio.begin(433.0, 125.0, 9, 7, 0x12, 17);
    if (state == RADIOLIB_ERR_NONE) {
        radio.setDio1Action(onLoraDio1);
        radio.startReceive();
        loraReady = true;
        Serial.println("[LoRa] SX1262 433 MHz Ready");
    } else {
        loraReady = false;
        Serial.printf("[LoRa] Init failed, code %d\n", state);
    }
}

void setup() {
    Serial.begin(115200);
    Serial1.begin(STM32_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);

    // Включаем питание OLED (Vext = LOW)
    pinMode(VEXT_CTRL_PIN, OUTPUT);
    digitalWrite(VEXT_CTRL_PIN, LOW);
    delay(50);

    u8g2.begin();
    updateOledDisplay();

    initWiFi();
    initBleElm327();
    initLoRa433();

    updateOledDisplay();
}

void loop() {
    // 1. Обработка клиента ECU Emulator Studio (TCP :8888 -> Serial1)
    if (studioServer.hasClient()) {
        if (studioClient && studioClient.connected()) studioClient.stop();
        studioClient = studioServer.available();
        studioClient.setNoDelay(true);
    }
    if (studioClient && studioClient.connected() && studioClient.available()) {
        uint8_t buf[128];
        int len = studioClient.read(buf, sizeof(buf));
        if (len > 0) {
            currentRoute = ActiveRoute::Studio;
            Serial1.write(buf, len);
        }
    }

    // 2. Обработка клиента Wi-Fi ELM327 (TCP :35000 -> Serial1)
    if (elmServer.hasClient()) {
        if (elmClient && elmClient.connected()) elmClient.stop();
        elmClient = elmServer.available();
        elmClient.setNoDelay(true);
    }
    if (elmClient && elmClient.connected() && elmClient.available()) {
        uint8_t buf[128];
        int len = elmClient.read(buf, sizeof(buf));
        if (len > 0) {
            currentRoute = ActiveRoute::Elm327;
            Serial1.write(buf, len);
        }
    }

    // 3. Обработка ответов от STM32 (Serial1 -> активный маршрут: Studio или ELM327 BLE/Wi-Fi)
    if (Serial1.available()) {
        uint8_t rxBuf[128];
        int rxLen = Serial1.read(rxBuf, sizeof(rxBuf));
        if (rxLen > 0) {
            if (currentRoute == ActiveRoute::Studio && studioClient && studioClient.connected()) {
                studioClient.write(rxBuf, rxLen);
            } else {
                if (elmClient && elmClient.connected()) {
                    elmClient.write(rxBuf, rxLen);
                }
                if (bleConnected && pBleNotifyChar) {
                    // BLE MTU по умолчанию ограничивает уведомления 20 байтами за пакет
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

    // 4. Приём команд от дистанционного пульта по LoRa 433 МГц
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
                // Пробрасываем пакет пульта в STM32
                Serial1.write(loraBuf, pktLen);
            }
        }
        radio.startReceive();
    }
    // 5. Обновление OLED-дисплея каждые 500 мс
    if (millis() - lastOledMs >= 500) {
    lastOledMs = millis();
    updateOledDisplay();
    }
}