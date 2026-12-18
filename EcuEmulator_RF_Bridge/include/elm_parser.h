#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "model_data.h"

constexpr int WINDOW_SIZE = 8;

struct DiagTelemetry {
    float load          = 24.0f;
    float ect           = 90.0f;
    float stft1         = 0.0f;
    float ltft1         = 0.0f;
    float fuelPress     = 360.0f;
    float mapKpa        = 33.0f;
    float rpm           = 760.0f;
    float speed         = 0.0f;
    float timing        = 6.5f;
    float iat           = 32.0f;
    float maf           = 2.7f;
    float throttle      = 12.5f;

    float s06MisfireMax = 0.0f;
    float s06CatRatio   = 0.35f;
    float s05O2Vmin     = 0.10f;
    float s05O2SwTime   = 72.0f;
    float s05B1S2Vmin   = 0.58f;
    float s05B1S2SwTime = 175.0f;

    char  dtcListStr[96] = "Нет активных DTC";
    char  vinStr[24]     = "Не считан";

    float histRpm[WINDOW_SIZE]  = {760, 760, 760, 760, 760, 760, 760, 760};
    float histLoad[WINDOW_SIZE] = {24, 24, 24, 24, 24, 24, 24, 24};
    float histMap[WINDOW_SIZE]  = {33, 33, 33, 33, 33, 33, 33, 33};
    float histThr[WINDOW_SIZE]  = {12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f, 12.5f};
    int   histIdx   = 0;
    int   histCount = 0;

    int      bestClass = 0;
    float    probs[TinyDiagModel::NUM_CLASSES] = {1.0f};
    float    probHist[3][TinyDiagModel::NUM_CLASSES] = {{0.0f}};
    int      probHistIdx   = 0;
    int      probHistCount = 0;
    uint32_t lastUpdateMs = 0;
    bool     hasLink = false;
};

inline int HexCharToVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

inline void DecodeDtcWord(uint16_t w, char out[6]) {
    const char sysChars[4] = {'P', 'C', 'B', 'U'};
    out[0] = sysChars[(w >> 14) & 0x03];
    snprintf(out + 1, 5, "%01X%01X%01X%01X", (w >> 12) & 0x03, (w >> 8) & 0x0F, (w >> 4) & 0x0F, w & 0x0F);
}

inline void ParseElmHexResponse(const char* resp, DiagTelemetry& state) {
    uint8_t bytes[64] = {0};
    int bCount = 0;

    const char* lineStart = resp;
    while (*lineStart && bCount < 64) {
        while (*lineStart == ' ' || *lineStart == '\r' || *lineStart == '\n' || *lineStart == '>') {
            lineStart++;
        }
        if (!*lineStart) break;

        const char* lineEnd = lineStart;
        while (*lineEnd && *lineEnd != '\r' && *lineEnd != '\n') {
            lineEnd++;
        }

        const char* p = lineStart;
        if ((p + 1 < lineEnd) && (p[0] >= '0' && p[0] <= '9') && p[1] == ':') {
            p += 2;
        }

        uint8_t lineBytes[48] = {0};
        int lineByteCnt = 0;
        bool validHexLine = true;

        while (p < lineEnd && lineByteCnt < 48) {
            while (p < lineEnd && *p == ' ') p++;
            if (p >= lineEnd) break;

            int hi = HexCharToVal(*p);
            int lo = (p + 1 < lineEnd) ? HexCharToVal(*(p + 1)) : -1;
            if (hi >= 0 && lo >= 0) {
                lineBytes[lineByteCnt++] = static_cast<uint8_t>((hi << 4) | lo);
                p += 2;
            } else {
                validHexLine = false;
                break;
            }
        }

        if (validHexLine && lineByteCnt >= 2 && lineBytes[0] >= 0x41 && lineBytes[0] <= 0x4A) {
            for (int i = 0; i < lineByteCnt && bCount < 64; ++i) {
                bytes[bCount++] = lineBytes[i];
            }
        } else if (validHexLine && bCount > 0 && lineByteCnt > 0) {
            for (int i = 0; i < lineByteCnt && bCount < 64; ++i) {
                bytes[bCount++] = lineBytes[i];
            }
        }

        lineStart = lineEnd;
    }

    if (bCount < 2) return;

    if (bytes[0] == 0x41 && bCount >= 3) {
        uint8_t pid = bytes[1];
        uint8_t A = bytes[2];
        uint8_t B = (bCount >= 4) ? bytes[3] : 0;

        switch (pid) {
            case 0x04: state.load = (A * 100.0f) / 255.0f; break;
            case 0x05: state.ect = static_cast<float>(A) - 40.0f; break;
            case 0x06: state.stft1 = ((static_cast<float>(A) - 128.0f) * 100.0f) / 128.0f; break;
            case 0x07: state.ltft1 = ((static_cast<float>(A) - 128.0f) * 100.0f) / 128.0f; break;
            case 0x0A: state.fuelPress = static_cast<float>(A) * 3.0f; break;
            case 0x0B: state.mapKpa = static_cast<float>(A); break;
            case 0x0C: state.rpm = ((static_cast<uint16_t>(A) << 8) | B) / 4.0f; break;
            case 0x0D: state.speed = static_cast<float>(A); break;
            case 0x0E: state.timing = (static_cast<float>(A) / 2.0f) - 64.0f; break;
            case 0x0F: state.iat = static_cast<float>(A) - 40.0f; break;
            case 0x10: state.maf = ((static_cast<uint16_t>(A) << 8) | B) / 100.0f; break;
            case 0x11: state.throttle = (A * 100.0f) / 255.0f; break;
            default: break;
        }
    } else if (bytes[0] == 0x46 && bCount >= 10) {
        uint8_t mid = bytes[1];
        uint16_t val = (static_cast<uint16_t>(bytes[4]) << 8) | bytes[5];
        uint16_t maxLim = (static_cast<uint16_t>(bytes[8]) << 8) | bytes[9];

        if (mid >= 0xA2 && mid <= 0xA5) {
            if (mid == 0xA2) state.s06MisfireMax = static_cast<float>(val);
            else if (val > state.s06MisfireMax) state.s06MisfireMax = static_cast<float>(val);
        } else if (mid == 0x21 && maxLim > 0) {
            state.s06CatRatio = static_cast<float>(val) / static_cast<float>(maxLim);
        }
    } else if (bytes[0] == 0x45 && bCount >= 4) {
        uint8_t tid = bytes[1];
        uint8_t sensor = bytes[2];
        uint8_t raw = bytes[3];
        if (sensor == 0x01) {
            if (tid == 0x07) state.s05O2Vmin = raw * 0.005f;
            else if (tid == 0x05) state.s05O2SwTime = raw * 4.0f;
        } else if (sensor == 0x02) {
            if (tid == 0x07) state.s05B1S2Vmin = raw * 0.005f;
            else if (tid == 0x05) state.s05B1S2SwTime = raw * 4.0f;
        }
    } else if (bytes[0] == 0x49 && bCount >= 20 && bytes[1] == 0x02) {
        memcpy(state.vinStr, bytes + 3, 17);
        state.vinStr[17] = '\0';
    } else if (bytes[0] == 0x43 && bCount >= 2) {
        uint8_t cnt = bytes[1];
        if (cnt == 0) {
            strcpy(state.dtcListStr, "Нет активных DTC");
        } else {
            state.dtcListStr[0] = '\0';
            for (uint8_t i = 0; i < cnt && (2 + i * 2 + 1) < bCount; ++i) {
                uint16_t w = (static_cast<uint16_t>(bytes[2 + i * 2]) << 8) | bytes[2 + i * 2 + 1];
                char code[6];
                DecodeDtcWord(w, code);
                if (i > 0) strncat(state.dtcListStr, ", ", sizeof(state.dtcListStr) - strlen(state.dtcListStr) - 1);
                strncat(state.dtcListStr, code, sizeof(state.dtcListStr) - strlen(state.dtcListStr) - 1);
            }
        }
    }
}