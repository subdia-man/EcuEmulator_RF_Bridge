#include <unity.h>
#include <vector>
#include <cstring>
#include "model_data.h"
#include "elm_parser.h"

void setUp(void) {
    TinyDiagModel::LoadDefaultWeights();
}

void tearDown(void) {}

// 1. Проверка декодирования 16-битных слов DTC (P, C, B, U)
void test_dtc_word_decoding(void) {
    char buf[6];
    DecodeDtcWord(0x0301, buf);
    TEST_ASSERT_EQUAL_STRING("P0301", buf);

    DecodeDtcWord(0x4035, buf);
    TEST_ASSERT_EQUAL_STRING("C0035", buf);

    DecodeDtcWord(0x8100, buf);
    TEST_ASSERT_EQUAL_STRING("B0100", buf);

    DecodeDtcWord(0xC100, buf);
    TEST_ASSERT_EQUAL_STRING("U0100", buf);
}

// 2. Разбор ответов Service 01 с пробелами (ATS1)
void test_parse_service01_with_spaces(void) {
    DiagTelemetry st;
    ParseElmHexResponse("41 0C 0B B8\r\n", st); // 3000 / 4 = 750 об/мин
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 750.0f, st.rpm);

    ParseElmHexResponse("41 05 84\r\n", st);    // 132 - 40 = 92 °C
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 92.0f, st.ect);

    ParseElmHexResponse("41 06 96\r\n", st);    // (150 - 128) * 100 / 128 = +17.1875 %
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 17.19f, st.stft1);
}

// 3. Разбор слитных ответов без пробелов (ATS0) и с эхом запроса
void test_parse_service01_compact_and_echo(void) {
    DiagTelemetry st;
    ParseElmHexResponse("010C\r410C1F40\r\n", st); // Эхо 010C + ответ 8000 / 4 = 2000 об/мин
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 2000.0f, st.rpm);

    ParseElmHexResponse("010B\r410B30\r\n", st);   // MAP = 0x30 = 48 кПа
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 48.0f, st.mapKpa);
}

// 4. Игнорирование ответов NO DATA и мусора
void test_parse_no_data_ignored(void) {
    DiagTelemetry st;
    st.rpm = 820.0f;
    ParseElmHexResponse("NO DATA\r\n", st);
    ParseElmHexResponse("SEARCHING...\r\nSTOPPED\r\n", st);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 820.0f, st.rpm);
}

// 5. Разбор многокадрового ISO-TP ответа Service 09 (VIN 17 символов)
void test_parse_service09_vin_isotp(void) {
    DiagTelemetry st;
    const char* rawVinResp =
        "014\r"
        "0: 49 02 01 31 46 41\r"
        "1: 36 50 38 43 46 35 48\r"
        "2: 35 31 30 30 30 30 31\r";
    ParseElmHexResponse(rawVinResp, st);
    TEST_ASSERT_EQUAL_STRING("1FA6P8CF5H5100001", st.vinStr);
}

// 6. Разбор Service 03 (список DTC) и Service 06 (счётчик пропусков зажигания)
void test_parse_service03_and_service06(void) {
    DiagTelemetry st;
    ParseElmHexResponse("43 02 03 01 01 71\r\n", st);
    TEST_ASSERT_EQUAL_STRING("P0301, P0171", st.dtcListStr);

    // Service 06: MID 0xA2, TID 0x0B, UASID 0x01, Val = 0x002A (42), Min = 0, Max = 15
    ParseElmHexResponse("46 A2 0B 01 00 2A 00 00 00 0F\r\n", st);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 42.0f, st.s06MisfireMax);
}

// 7. Проверка инференса TinyML на исправном двигателе (Класс 0)
void test_tinyml_predict_normal_engine(void) {
    float feats[TinyDiagModel::INPUT_DIM] = {
        24.0f, 90.0f, 0.0f, 0.5f, 360.0f,
        33.0f, 760.0f, 0.0f, 6.5f, 32.0f,
        2.7f, 12.5f, 14.0f, 1.0f, 1.0f,
        0.2f, 0.0f, 0.35f, 0.11f, 70.0f, 0.58f, 175.0f,
        0.5f, (2.7f * 10000.0f) / (760.0f * 33.0f), 1.0f
    };
    float probs[TinyDiagModel::NUM_CLASSES] = {0};
    int cls = TinyDiagModel::Predict(feats, probs);

    char msg[64];
    snprintf(msg, sizeof(msg), "Pred=%d, p0=%.3f, pMax=%.3f", cls, probs[0], probs[cls]);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cls, msg);
    TEST_ASSERT_TRUE_MESSAGE(probs[0] > 0.40f, msg);
}

// 8. Проверка инференса TinyML на отказе свечи зажигания (Класс 1)
void test_tinyml_predict_spark_plug_misfire(void) {
    float feats[TinyDiagModel::INPUT_DIM] = {
        36.5f, 92.0f, 13.5f, 9.8f, 360.0f,
        46.5f, 740.0f, 0.0f, 9.0f, 34.0f,
        3.4f, 16.0f, 82.0f, 6.2f, 5.5f,
        0.4f, 38.0f, 0.40f, 0.04f, 75.0f, 0.58f, 175.0f,
        23.3f, (3.4f * 10000.0f) / (740.0f * 46.5f), 0.0f
    };
    float probs[TinyDiagModel::NUM_CLASSES] = {0};
    int cls = TinyDiagModel::Predict(feats, probs);

    TEST_ASSERT_EQUAL_INT(1, cls);
    TEST_ASSERT_TRUE(probs[1] > 0.70f);
}

// 9. Проверка валидации бинарного OTA-загрузчика весов TML1 (защита от битых файлов)
void test_ota_model_loader_validation(void) {
    uint8_t badMagic[32] = { 'B', 'A', 'D', '!' };
    TEST_ASSERT_FALSE(TinyDiagModel::LoadWeightsFromBuffer(badMagic, sizeof(badMagic)));
    TEST_ASSERT_FALSE(TinyDiagModel::loadedFromLittleFs);

    // Собираем валидный бинарный буфер TML1 из текущих весов
    constexpr size_t TOTAL_BYTES = 16 + sizeof(TinyDiagModel::featMean) + sizeof(TinyDiagModel::featStd) +
                                   sizeof(TinyDiagModel::w1) + sizeof(TinyDiagModel::b1) +
                                   sizeof(TinyDiagModel::w2) + sizeof(TinyDiagModel::b2);
    std::vector<uint8_t> validBin(TOTAL_BYTES, 0);
    memcpy(validBin.data(), "TML1", 4);
    uint32_t dims[3] = { TinyDiagModel::INPUT_DIM, TinyDiagModel::HIDDEN_DIM, TinyDiagModel::NUM_CLASSES };
    memcpy(validBin.data() + 4, dims, 12);

    TEST_ASSERT_TRUE(TinyDiagModel::LoadWeightsFromBuffer(validBin.data(), validBin.size()));
    TEST_ASSERT_TRUE(TinyDiagModel::loadedFromLittleFs);
}

int main(int argc, char** argv) {
    UNITY_BEGIN();
    RUN_TEST(test_dtc_word_decoding);
    RUN_TEST(test_parse_service01_with_spaces);
    RUN_TEST(test_parse_service01_compact_and_echo);
    RUN_TEST(test_parse_no_data_ignored);
    RUN_TEST(test_parse_service09_vin_isotp);
    RUN_TEST(test_parse_service03_and_service06);
    RUN_TEST(test_tinyml_predict_normal_engine);
    RUN_TEST(test_tinyml_predict_spark_plug_misfire);
    RUN_TEST(test_ota_model_loader_validation);
    return UNITY_END();
}