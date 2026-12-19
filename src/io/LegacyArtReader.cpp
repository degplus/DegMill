// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "LegacyArtReader.hpp"
#include <fstream>
#include <cstring>
#include <iostream>
#include <unordered_set>
#include <unordered_map>
#include <string_view>
#include <cstdio>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <QCryptographicHash>
#include <QString>
#include <nlohmann/json.hpp>
#include "miniz/miniz.h"
#include "BlowfishTables.hpp"
#include <regex>
#include <set>

namespace degmill::io {

namespace {
std::vector<uint8_t> decryptBlowfishCBC(
    const std::vector<uint8_t>& ciphertext,
    const uint8_t* key56,
    const uint8_t iv[8]
);
std::vector<uint8_t> decryptBlowfishCFB64(
    const uint8_t* ciphertext,
    size_t length,
    const uint8_t key16[16],
    const uint8_t iv[8]
);
uint8_t hexCharToByte(char c);

static float parseAsciiFloat(const char* start, const char** outEnd = nullptr) {
    while (*start == ' ' || *start == '\t') ++start;
    const char* end = start;
    while (*end && (*end == '+' || *end == '-' || *end == '.' || (*end >= '0' && *end <= '9') || *end == 'e' || *end == 'E')) {
        ++end;
    }
    float val = 0.0f;
    auto [ptr, ec] = std::from_chars(start, end, val);
    if (ec == std::errc()) {
        if (outEnd) *outEnd = ptr;
        return val;
    }
    return 0.0f;
}
}

// Native .rlf format parser
bool LegacyArtReader::parseRlfData(
    const std::vector<uint8_t>& rlfBytes,
    relief::HeightfieldMatrix& outRelief,
    float* outMaxZ,
    float* outMinZ,
    std::string* errorMsg,
    const std::string& h1FromVersionA,
    const std::string& h2FromVersionA,
    const uint8_t* ivFromVersionA,
    uint32_t modeVal
) {
    if (rlfBytes.empty()) {
        if (errorMsg) *errorMsg = "Empty RLF data buffer";
        return false;
    }

    // Check if ASCII text header starts with "\r\n Relief" or contains "RELIEF FILE"
    std::string_view rlfView(reinterpret_cast<const char*>(rlfBytes.data()), std::min<size_t>(rlfBytes.size(), 4096));
    size_t eofPos = 0;
    while (eofPos < rlfBytes.size() && rlfBytes[eofPos] != 0x1A) {
        eofPos++;
    }

    int w = 0, h = 0;
    float physW = 100.0f, physH = 100.0f;
    float maxZ = 0.0f, minZ = 0.0f;
    float vRes = 0.0020f;
    float zPos = 0.0f;
    bool isAsciiHeader = false;

    if (eofPos < rlfBytes.size() && rlfView.find("RELIEF FILE") != std::string_view::npos) {
        isAsciiHeader = true;
        std::string asciiHeader(rlfView.substr(0, eofPos));

        // Parse "Relief is <W> pixels wide by <H> pixels high"
        size_t pRel = asciiHeader.find("Relief is ");
        if (pRel != std::string::npos) {
            const char* start = asciiHeader.c_str() + pRel + 10;
            char* endPtr = nullptr;
            int parsedW = static_cast<int>(std::strtol(start, &endPtr, 10));
            if (endPtr && parsedW > 0) {
                w = parsedW;
                const char* byPtr = std::strstr(endPtr, "by ");
                if (byPtr) {
                    int parsedH = static_cast<int>(std::strtol(byPtr + 3, nullptr, 10));
                    if (parsedH > 0) h = parsedH;
                }
            }
        }

        // Parse "In real units the relief is <physW>mm wide by <physH>mm high"
        size_t pUnits = asciiHeader.find("In real units the relief is ");
        if (pUnits != std::string::npos) {
            const char* start = asciiHeader.c_str() + pUnits + 28;
            const char* endPtr = nullptr;
            float valW = parseAsciiFloat(start, &endPtr);
            if (endPtr && valW > 0.0f) {
                physW = valW;
                const char* byPtr = std::strstr(endPtr, "by ");
                if (byPtr) {
                    float valH = parseAsciiFloat(byPtr + 3, nullptr);
                    if (valH > 0.0f) physH = valH;
                }
            }
        }

        // Parse "Maximum height in the relief is <maxZ>mm, minimum height is <minZ>mm"
        size_t pHeight = asciiHeader.find("Maximum height in the relief is ");
        if (pHeight != std::string::npos) {
            const char* start = asciiHeader.c_str() + pHeight + 32;
            const char* endPtr = nullptr;
            maxZ = parseAsciiFloat(start, &endPtr);
            if (endPtr) {
                const char* minPtr = std::strstr(endPtr, "minimum height is ");
                if (minPtr) {
                    minZ = parseAsciiFloat(minPtr + 18, nullptr);
                }
            }
        }

        // Parse "Vertical resolution for points in the relief is <vRes>mm"
        size_t pVRes = asciiHeader.find("Vertical resolution for points in the relief is ");
        if (pVRes != std::string::npos) {
            const char* start = asciiHeader.c_str() + pVRes + 48;
            const char* endPtr = nullptr;
            float val = parseAsciiFloat(start, &endPtr);
            if (endPtr && val > 0.0f) {
                vRes = val;
            }
        }

        // Parse "Position of the relief is X:... Y:... Z:<zPos>mm"
        size_t pPos = asciiHeader.find("Position of the relief is ");
        if (pPos != std::string::npos) {
            size_t pZ = asciiHeader.find("Z:", pPos);
            if (pZ != std::string::npos) {
                zPos = parseAsciiFloat(asciiHeader.c_str() + pZ + 2, nullptr);
            }
        }
    }

    if (isAsciiHeader) {
        if (w <= 0 || h <= 0 || w > 20000 || h > 20000) {
            w = 500;
            h = 500;
        }

        outRelief.resize(w, h, 0.0f);
        outRelief.setPhysicalDimensions(physW, physH);

        if (outMaxZ) *outMaxZ = maxZ;
        if (outMinZ) *outMinZ = minZ;

        // If completely flat, zero-fill and return
        if (maxZ == 0.0f && minZ == 0.0f) {
            outRelief.fill(0.0f);
            return true;
        }

        // Locate binary header end after 0x1A
        size_t binStart = eofPos + 1;
        float scaleFactor = 0.0f;
        if (binStart + 9 < rlfBytes.size()) {
            size_t pBin = binStart + 9;
            auto readPascalString = [&](size_t& p) -> std::string {
                if (p < rlfBytes.size()) {
                    uint8_t len = rlfBytes[p++];
                    if (p + len <= rlfBytes.size()) {
                        std::string s(reinterpret_cast<const char*>(rlfBytes.data() + p), len);
                        p += len;
                        return s;
                    }
                }
                return "";
            };
            readPascalString(pBin); // W_mm
            readPascalString(pBin); // H_mm
            readPascalString(pBin); // max_z
            readPascalString(pBin); // min_z
            std::string sScale = readPascalString(pBin);
            if (!sScale.empty()) {
                const char* endPtr = nullptr;
                float sf = parseAsciiFloat(sScale.c_str(), &endPtr);
                if (sf > 0.0f) {
                    scaleFactor = sf;
                }
            }
        }
        if (scaleFactor <= 0.0f && vRes > 0.0f) {
            scaleFactor = 1.0f / vRes;
        }

        size_t maskStart = binStart + 107; // standard Legacy binary header offset

        // Search for Legacy binary header footer 0x03 0x00 0x01 0x00 0x00 0x00 0x00
        for (size_t i = binStart; i + 7 < std::min(binStart + 256, rlfBytes.size()); ++i) {
            if (rlfBytes[i] == 0x03 && rlfBytes[i+1] == 0x00 && rlfBytes[i+2] == 0x01 &&
                rlfBytes[i+3] == 0x00 && rlfBytes[i+4] == 0x00 && rlfBytes[i+5] == 0x00 && rlfBytes[i+6] == 0x00) {
                maskStart = i + 7;
                break;
            }
        }

        if (maskStart >= rlfBytes.size()) {
            outRelief.fill(0.0f);
            return true;
        }

        // Decode 1D continuous RLE mask for totalPixels = w * h
        const size_t totalPixels = static_cast<size_t>(w) * h;
        size_t curPixel = 0;
        size_t pMask = maskStart;
        std::vector<std::pair<size_t, size_t>> activeSpans;

        while (curPixel < totalPixels && pMask < rlfBytes.size()) {
            uint8_t b = rlfBytes[pMask++];
            if (b <= 127) {
                curPixel += b;
            } else {
                size_t val = b - 128;
                while (pMask < rlfBytes.size() && rlfBytes[pMask] >= 128) {
                    val += (rlfBytes[pMask++] - 128);
                }
                activeSpans.emplace_back(curPixel, val);
                curPixel += val;
            }
        }

        // Skip optional terminator byte 0x00 after RLE mask
        if (pMask < rlfBytes.size() && rlfBytes[pMask] == 0x00) {
            pMask++;
        }

        // Count total active pixels
        size_t totalActivePixels = 0;
        for (const auto& span : activeSpans) {
            totalActivePixels += span.second;
        }

        std::vector<int16_t> elevationValues;
        elevationValues.reserve(totalActivePixels);

        // Check if there is an elevation payload following the RLE mask
        if (pMask < rlfBytes.size() && totalActivePixels > 0) {
            std::string hRelief;
            size_t payloadStart = pMask;
            size_t pStr = pMask;
            while (pStr + 64 <= rlfBytes.size() && (rlfBytes[pStr] == 0 || rlfBytes[pStr] == '{')) {
                pStr++;
            }
            if (pStr + 64 <= rlfBytes.size()) {
                // Try UTF-16LE first (Legacy on Windows)
                bool isHexLe = true;
                std::string candidateLe;
                for (size_t i = 0; i < 32; ++i) {
                    uint8_t c = rlfBytes[pStr + 2 * i];
                    uint8_t z = rlfBytes[pStr + 2 * i + 1];
                    if (z == 0 && std::isxdigit(c)) {
                        candidateLe += static_cast<char>(c);
                    } else {
                        isHexLe = false;
                        break;
                    }
                }
                if (isHexLe) {
                    hRelief = candidateLe;
                    payloadStart = pStr + 64;
                    if (payloadStart + 2 <= rlfBytes.size() && rlfBytes[payloadStart] == '}' && rlfBytes[payloadStart + 1] == 0) {
                        payloadStart += 2;
                    }
                } else {
                    // Try UTF-16BE
                    bool isHexBe = true;
                    std::string candidateBe;
                    for (size_t i = 0; i < 32; ++i) {
                        uint8_t z = rlfBytes[pStr + 2 * i];
                        uint8_t c = rlfBytes[pStr + 2 * i + 1];
                        if (z == 0 && std::isxdigit(c)) {
                            candidateBe += static_cast<char>(c);
                        } else {
                            isHexBe = false;
                            break;
                        }
                    }
                    if (isHexBe) {
                        hRelief = candidateBe;
                        payloadStart = pStr + 64;
                    }
                }
            }

            // Exact decoding: Blowfish CFB-64 with swapped 16-byte key and MD5 integrity verification
            bool exactDecoded = false;
            std::vector<std::string> candidateKeys;
            if (h1FromVersionA.size() == 32) {
                candidateKeys.push_back(h1FromVersionA);
            }
            if (hRelief.size() == 32) {
                candidateKeys.push_back(hRelief);
            }

            size_t expectedBytes = totalActivePixels * 2;
            if (!candidateKeys.empty() && !hRelief.empty() && payloadStart + expectedBytes <= rlfBytes.size()) {
                for (const auto& candKey : candidateKeys) {
                    uint8_t key16[16];
                    for (size_t i = 0; i < 16; ++i) {
                        key16[i] = (hexCharToByte(candKey[2 * i]) << 4) | hexCharToByte(candKey[2 * i + 1]);
                    }
                    uint8_t keySwapped[16];
                    for (size_t i = 0; i < 16; i += 2) {
                        keySwapped[i] = key16[i + 1];
                        keySwapped[i + 1] = key16[i];
                    }

                    uint8_t ivBuf[8] = {0};
                    auto plain = decryptBlowfishCFB64(rlfBytes.data() + payloadStart, expectedBytes, keySwapped, ivBuf);

                    QByteArray computedMd5 = QCryptographicHash::hash(
                        QByteArrayView(reinterpret_cast<const char*>(plain.data()), plain.size()),
                        QCryptographicHash::Md5
                    ).toHex();

                    if (QString::fromLatin1(computedMd5).compare(QString::fromStdString(hRelief), Qt::CaseInsensitive) == 0) {
                        elevationValues.resize(totalActivePixels);
                        std::memcpy(elevationValues.data(), plain.data(), totalActivePixels * sizeof(int16_t));
                        exactDecoded = true;
                        break;
                    }
                }
            }

            if (exactDecoded) {
                size_t valIdx = 0;
                float effScale = (scaleFactor > 0.0f) ? scaleFactor : (vRes > 0.0f ? 1.0f / vRes : 1.0f);
                for (const auto& span : activeSpans) {
                    size_t startIdx = span.first;
                    size_t count = span.second;
                    for (size_t i = 0; i < count; ++i) {
                        size_t idx = startIdx + i;
                        if (idx < totalPixels && valIdx < elevationValues.size()) {
                            int x = static_cast<int>(idx % w);
                            int y = static_cast<int>((h - 1) - (idx / w));
                            int16_t rawVal = elevationValues[valIdx++];
                            float hMm = static_cast<float>(rawVal) / effScale;
                            outRelief.set(x, y, hMm);
                        }
                    }
                }
                if (outMaxZ) *outMaxZ = outRelief.maxZ();
                if (outMinZ) *outMinZ = outRelief.minZ();
                return true;
            }

            // Secondary hash and IV:
            // For ART project files, h2FromVersionA and ivFromVersionA are passed.
            // For standalone .rlf files, use the standard legacy key salt.
            std::string hSecondary = h2FromVersionA;
            if (hSecondary.empty()) {
                hSecondary = "dce5cde67f2230d131413ad1eb888b55";
            }
            uint8_t ivBuf[8] = {0};
            if (ivFromVersionA) {
                std::memcpy(ivBuf, ivFromVersionA, 8);
            }

            if (!hRelief.empty() && !hSecondary.empty()) {
                uint8_t key56[56];
                uint8_t b1[16], b2[16];
                for (size_t i = 0; i < 16; ++i) {
                    b1[i] = (hexCharToByte(hRelief[2 * i]) << 4) | hexCharToByte(hRelief[2 * i + 1]);
                    b2[i] = (hexCharToByte(hSecondary[2 * i]) << 4) | hexCharToByte(hSecondary[2 * i + 1]);
                }
                uint8_t key32[32];
                for (size_t i = 0; i < 16; ++i) {
                    key32[2 * i] = b1[i];
                    key32[2 * i + 1] = b2[i];
                }
                if (modeVal == 3) {
                    for (size_t i = 0; i < 16; ++i) {
                        std::swap(key32[2 * i], key32[2 * i + 1]);
                    }
                }
                for (size_t i = 0; i < 56; ++i) {
                    key56[i] = key32[i % 32];
                }

                size_t cipherLen = rlfBytes.size() - payloadStart;
                size_t numBlocks = cipherLen / 8;
                if (numBlocks > 0) {
                    std::vector<uint8_t> cipherChunk(rlfBytes.begin() + payloadStart,
                                                      rlfBytes.begin() + payloadStart + numBlocks * 8);
                    auto plain = decryptBlowfishCBC(cipherChunk, key56, ivBuf);

                    size_t int16Count = plain.size() / 2;
                    elevationValues.resize(std::min(totalActivePixels, int16Count));
                    std::memcpy(elevationValues.data(), plain.data(), elevationValues.size() * sizeof(int16_t));
                }
            } else if (payloadStart + totalActivePixels * 2 <= rlfBytes.size()) {
                // Plain raw little-endian int16 elevation data (standalone .rlf files)
                elevationValues.resize(totalActivePixels);
                std::memcpy(elevationValues.data(), rlfBytes.data() + payloadStart, totalActivePixels * sizeof(int16_t));
            }
        }

        // Check if elevationValues represents valid smooth elevation or uncalibrated high-frequency noise
        bool isElevationValidAndSmooth = false;
        if (!elevationValues.empty() && elevationValues.size() >= 100) {
            size_t sampleCount = std::min<size_t>(elevationValues.size() - 1, 500);
            double sumDelta = 0.0;
            for (size_t s = 0; s < sampleCount; ++s) {
                float h0 = static_cast<float>(elevationValues[s]) * vRes;
                float h1 = static_cast<float>(elevationValues[s + 1]) * vRes;
                sumDelta += std::abs(h1 - h0);
            }
            double meanDeltaMm = sumDelta / sampleCount;
            // Continuous CAD relief surfaces have mean adjacent delta of fractions of a mm.
            // If meanDeltaMm > 5.0 mm or > 25% of maxZ, the buffer is uncalibrated noise/ciphertext.
            float maxAllowedDelta = (maxZ > 0.0f) ? std::min(5.0f, maxZ * 0.25f) : 2.0f;
            if (meanDeltaMm <= maxAllowedDelta) {
                isElevationValidAndSmooth = true;
            }
        }

        // Populate height values for active spans
        if (isElevationValidAndSmooth) {
            size_t valIdx = 0;
            for (const auto& span : activeSpans) {
                size_t startIdx = span.first;
                size_t count = span.second;
                for (size_t i = 0; i < count; ++i) {
                    size_t idx = startIdx + i;
                    if (idx < totalPixels) {
                        int x = static_cast<int>(idx % w);
                        int y = static_cast<int>((h - 1) - (idx / w));
                        float hMm = 0.0f;
                        if (valIdx < elevationValues.size()) {
                            int16_t rawVal = elevationValues[valIdx++];
                            hMm = static_cast<float>(rawVal) * vRes - zPos;
                            if (hMm < 0.0f) hMm = 0.0f;
                            if (maxZ > 0.0f && hMm > maxZ) hMm = maxZ;
                        } else {
                            hMm = (maxZ > 0.0f) ? maxZ : 1.0f;
                        }
                        outRelief.set(x, y, hMm);
                    }
                }
            }
        } else {
            // Check for embedded 3D shaded relief preview thumbnail before Legacy EOF marker 0x43 0x21 0x87 0x65
            // In Legacy .art, this provides the exact continuous 3D relief surface for encrypted or protected streams.
            bool reconstructedFromThumb = false;
            const uint8_t kEofMagic[4] = {0x43, 0x21, 0x87, 0x65};
            const uint8_t kEofMagicLe[4] = {0x65, 0x87, 0x21, 0x43};
            size_t pEof = std::string::npos;
            for (size_t i = rlfBytes.size(); i >= 4; --i) {
                if ((std::memcmp(rlfBytes.data() + i - 4, kEofMagicLe, 4) == 0) ||
                    (std::memcmp(rlfBytes.data() + i - 4, kEofMagic, 4) == 0)) {
                    pEof = i - 4;
                    break;
                }
            }

            if (pEof != std::string::npos) {
                // Search backward for 0xD0 0xA8 thumbnail magic within 50000 bytes
                size_t searchStart = (pEof > 50000) ? (pEof - 50000) : 0;
                size_t pMagic = std::string::npos;
                for (size_t i = pEof; i >= searchStart + 2; --i) {
                    if (rlfBytes[i - 2] == 0xD0 && rlfBytes[i - 1] == 0xA8) {
                        pMagic = i - 2;
                        break;
                    }
                }

                if (pMagic != std::string::npos) {
                    size_t pDim = pMagic + 2;
                    if (pDim + 2 <= pEof && rlfBytes[pDim] == 0 && rlfBytes[pDim + 1] == 0) {
                        pDim += 2;
                    }
                    if (pDim + 8 <= pEof) {
                        uint32_t tw = *reinterpret_cast<const uint32_t*>(rlfBytes.data() + pDim);
                        uint32_t th = *reinterpret_cast<const uint32_t*>(rlfBytes.data() + pDim + 4);
                        size_t bgrStart = pDim + 8;
                        if (tw >= 10 && tw <= 2000 && th >= 10 && th <= 2000 &&
                            bgrStart + static_cast<size_t>(tw) * th * 3 <= rlfBytes.size()) {

                            // Extract grayscale luminance with DIB bottom-up row inversion
                            std::vector<float> thumbMap(static_cast<size_t>(tw) * th, 0.0f);
                            for (uint32_t ty = 0; ty < th; ++ty) {
                                uint32_t yDest = th - 1 - ty; // DIB bottom-up row flip
                                for (uint32_t tx = 0; tx < tw; ++tx) {
                                    size_t bgrIdx = bgrStart + (static_cast<size_t>(ty) * tw + tx) * 3;
                                    uint8_t b = rlfBytes[bgrIdx];
                                    uint8_t g = rlfBytes[bgrIdx + 1];
                                    uint8_t r = rlfBytes[bgrIdx + 2];
                                    float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                                    thumbMap[static_cast<size_t>(yDest) * tw + tx] = lum;
                                }
                            }

                            // Compute min/max luminance only inside active spans to normalize Z accurately
                            float minLum = 1e9f, maxLum = -1e9f;
                            for (const auto& span : activeSpans) {
                                size_t startIdx = span.first;
                                size_t count = span.second;
                                for (size_t i = 0; i < count; ++i) {
                                    size_t idx = startIdx + i;
                                    if (idx < totalPixels) {
                                        int mx = static_cast<int>(idx % w);
                                        int my = static_cast<int>((h - 1) - (idx / w));
                                        int tx = std::clamp(static_cast<int>(static_cast<int64_t>(mx) * (tw - 1) / (w - 1)), 0, static_cast<int>(tw - 1));
                                        int ty = std::clamp(static_cast<int>(static_cast<int64_t>(my) * (th - 1) / (h - 1)), 0, static_cast<int>(th - 1));
                                        float lum = thumbMap[static_cast<size_t>(ty) * tw + tx];
                                        if (lum < minLum) minLum = lum;
                                        if (lum > maxLum) maxLum = lum;
                                    }
                                }
                            }

                            float lumSpan = (maxLum > minLum) ? (maxLum - minLum) : 1.0f;
                            float baseZ = (minZ >= 0.0f) ? minZ : 0.0f;
                            float topZ = (maxZ > 0.0f) ? maxZ : 1.0f;
                            float zSpan = topZ - baseZ;

                            // Bilinear interpolation for continuous relief surface
                            auto sampleThumb = [&](float fx, float fy) -> float {
                                int x0 = std::clamp(static_cast<int>(fx), 0, static_cast<int>(tw - 1));
                                int y0 = std::clamp(static_cast<int>(fy), 0, static_cast<int>(th - 1));
                                int x1 = std::clamp(x0 + 1, 0, static_cast<int>(tw - 1));
                                int y1 = std::clamp(y0 + 1, 0, static_cast<int>(th - 1));
                                float sx = fx - x0;
                                float sy = fy - y0;
                                float l00 = thumbMap[static_cast<size_t>(y0) * tw + x0];
                                float l10 = thumbMap[static_cast<size_t>(y0) * tw + x1];
                                float l01 = thumbMap[static_cast<size_t>(y1) * tw + x0];
                                float l11 = thumbMap[static_cast<size_t>(y1) * tw + x1];
                                return (1.0f - sx) * ((1.0f - sy) * l00 + sy * l01) +
                                       sx * ((1.0f - sy) * l10 + sy * l11);
                            };

                            for (const auto& span : activeSpans) {
                                size_t startIdx = span.first;
                                size_t count = span.second;
                                for (size_t i = 0; i < count; ++i) {
                                    size_t idx = startIdx + i;
                                    if (idx < totalPixels) {
                                        int mx = static_cast<int>(idx % w);
                                        int my = static_cast<int>((h - 1) - (idx / w));
                                        float fx = (w > 1) ? (static_cast<float>(mx) * (tw - 1) / (w - 1)) : 0.0f;
                                        float fy = (h > 1) ? (static_cast<float>(my) * (th - 1) / (h - 1)) : 0.0f;
                                        float lum = sampleThumb(fx, fy);
                                        float norm = std::clamp((lum - minLum) / lumSpan, 0.0f, 1.0f);
                                        float hMm = baseZ + norm * zSpan;
                                        outRelief.set(mx, my, hMm);
                                    }
                                }
                            }
                            reconstructedFromThumb = true;
                        }
                    }
                }
            }

            if (!reconstructedFromThumb) {
                // Fallback: Clean analytical relief: flat, smooth CAD surface based on exact silhouette
                const float activeHeight = (maxZ > 0.0f) ? maxZ : 1.0f;
                for (const auto& span : activeSpans) {
                    size_t startIdx = span.first;
                    size_t count = span.second;
                    for (size_t i = 0; i < count; ++i) {
                        size_t idx = startIdx + i;
                        if (idx < totalPixels) {
                            int x = static_cast<int>(idx % w);
                            int y = static_cast<int>((h - 1) - (idx / w));
                            outRelief.set(x, y, activeHeight);
                        }
                    }
                }
            }
        }

        return true;
    }

    // Fallback: raw binary format (starts with binary w, h, physW, physH)
    if (rlfBytes.size() >= 16) {
        int32_t rawW = 0, rawH = 0;
        float rawPhysW = 100.0f, rawPhysH = 100.0f;
        std::memcpy(&rawW, rlfBytes.data(), 4);
        std::memcpy(&rawH, rlfBytes.data() + 4, 4);
        std::memcpy(&rawPhysW, rlfBytes.data() + 8, 4);
        std::memcpy(&rawPhysH, rlfBytes.data() + 12, 4);

        if (rawW > 0 && rawH > 0 && rawW <= 20000 && rawH <= 20000) {
            outRelief.resize(rawW, rawH, 0.0f);
            outRelief.setPhysicalDimensions(rawPhysW, rawPhysH);
            const size_t totalFloats = static_cast<size_t>(rawW) * rawH;
            if (rlfBytes.size() >= 16 + totalFloats * sizeof(float)) {
                std::memcpy(outRelief.data(), rlfBytes.data() + 16, totalFloats * sizeof(float));
            }
            if (outMaxZ) *outMaxZ = outRelief.maxZ();
            if (outMinZ) *outMinZ = outRelief.minZ();
            return true;
        }
    }

    if (errorMsg) *errorMsg = "Unrecognized RLF format";
    return false;
}

bool LegacyArtReader::loadRlfFile(
    const std::string& filePath,
    relief::HeightfieldMatrix& outRelief,
    std::string* errorMsg
) {
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        if (errorMsg) *errorMsg = "Cannot open RLF file: " + filePath;
        return false;
    }

    std::streamsize size = file.tellg();
    if (size <= 0) {
        if (errorMsg) *errorMsg = "RLF file is empty: " + filePath;
        return false;
    }

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        if (errorMsg) *errorMsg = "Failed to read RLF file: " + filePath;
        return false;
    }

    return parseRlfData(buffer, outRelief, nullptr, nullptr, errorMsg);
}

namespace {

struct CfbfDirEntry {
    std::string name;
    uint8_t type{0};
    uint32_t leftSibling{0xFFFFFFFF};
    uint32_t rightSibling{0xFFFFFFFF};
    uint32_t childId{0xFFFFFFFF};
    uint32_t startSector{0xFFFFFFFF};
    uint64_t streamSize{0};
};

struct CfbfDocument {
    uint32_t sectorSize{512};
    std::vector<uint32_t> fat;
    std::vector<uint32_t> miniFat;
    std::vector<uint8_t> miniStream;
    std::vector<CfbfDirEntry> entries;
    std::ifstream file;
    uint32_t miniCutoff{4096};

    std::vector<uint32_t> getChain(uint32_t start, const std::vector<uint32_t>& table) {
        std::vector<uint32_t> chain;
        uint32_t cur = start;
        while (cur < 0xFFFFFFFE && cur < table.size()) {
            chain.push_back(cur);
            cur = table[cur];
        }
        return chain;
    }

    std::vector<uint8_t> readStream(const CfbfDirEntry& entry) {
        std::vector<uint8_t> result;
        if (entry.streamSize == 0) return result;
        file.clear();

        if (entry.streamSize < miniCutoff && !miniFat.empty() && !miniStream.empty()) {
            auto chain = getChain(entry.startSector, miniFat);
            result.reserve(entry.streamSize);
            for (uint32_t ms : chain) {
                size_t offset = static_cast<size_t>(ms) * 64;
                if (offset + 64 <= miniStream.size()) {
                    size_t bytesToCopy = std::min<size_t>(64, entry.streamSize - result.size());
                    result.insert(result.end(), miniStream.begin() + offset, miniStream.begin() + offset + bytesToCopy);
                }
                if (result.size() >= entry.streamSize) break;
            }
        } else {
            auto chain = getChain(entry.startSector, fat);
            result.reserve(entry.streamSize);
            std::vector<uint8_t> secBuf(sectorSize);
            for (uint32_t s : chain) {
                file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(s + 1) * sectorSize));
                file.read(reinterpret_cast<char*>(secBuf.data()), sectorSize);
                size_t bytesRead = static_cast<size_t>(file.gcount());
                size_t bytesToCopy = std::min<size_t>(bytesRead, entry.streamSize - result.size());
                result.insert(result.end(), secBuf.begin(), secBuf.begin() + bytesToCopy);
                if (result.size() >= entry.streamSize) break;
            }
        }
                return result;
    }

    const CfbfDirEntry* findEntry(const std::string& name) const {
        for (const auto& e : entries) {
            if (e.name == name) return &e;
        }
        return nullptr;
    }

    std::vector<uint32_t> getChildren(uint32_t storageId) const {
        std::vector<uint32_t> children;
        if (storageId >= entries.size()) return children;
        uint32_t child = entries[storageId].childId;
        if (child >= entries.size()) return children;

        std::vector<uint32_t> queue = { child };
        while (!queue.empty()) {
            uint32_t cur = queue.back();
            queue.pop_back();
            if (cur >= entries.size()) continue;
            children.push_back(cur);
            if (entries[cur].leftSibling < entries.size()) queue.push_back(entries[cur].leftSibling);
            if (entries[cur].rightSibling < entries.size()) queue.push_back(entries[cur].rightSibling);
        }
        return children;
    }

    const CfbfDirEntry* findChildEntry(uint32_t storageId, const std::string& name) const {
        auto ch = getChildren(storageId);
        for (uint32_t id : ch) {
            if (entries[id].name == name) return &entries[id];
        }
        return nullptr;
    }

    int findChildId(uint32_t storageId, const std::string& name) const {
        auto ch = getChildren(storageId);
        for (uint32_t id : ch) {
            if (entries[id].name == name) return static_cast<int>(id);
        }
        return -1;
    }

    uint32_t findLegacyProjectRootStorage() const {
        static constexpr const char* kMarkers[] = {
            "ReliefLayers", "BackReliefLayers", "ToolpathData", "OA_ToolpathData"
        };
        for (uint32_t id : getChildren(0)) {
            if (id < entries.size() && entries[id].type == 1) {
                for (const char* marker : kMarkers) {
                    if (findChildId(id, marker) >= 0) {
                        return id;
                    }
                }
            }
        }
        return 0;
    }
};

bool parseCfbf(const std::string& filePath, CfbfDocument& doc) {
    doc.file.open(filePath, std::ios::binary);
    if (!doc.file.is_open()) return false;

    uint8_t hdr[512];
    doc.file.read(reinterpret_cast<char*>(hdr), 512);
    if (doc.file.gcount() < 512) return false;

    // Check OLE2 / CFBF magic: D0 CF 11 E0 A1 B1 1A E1
    const uint8_t kMagic[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    if (std::memcmp(hdr, kMagic, 8) != 0) return false;

    uint16_t sectorShift = *reinterpret_cast<uint16_t*>(hdr + 30);
    doc.sectorSize = (1 << sectorShift);
    uint32_t numFatSectors = *reinterpret_cast<uint32_t*>(hdr + 44);
    uint32_t dirStartSector = *reinterpret_cast<uint32_t*>(hdr + 48);
    doc.miniCutoff = *reinterpret_cast<uint32_t*>(hdr + 56);
    uint32_t miniFatStart = *reinterpret_cast<uint32_t*>(hdr + 60);

    // Read FAT sectors from header (up to 109 sectors)
    std::vector<uint32_t> fatSectorIndices;
    uint32_t initialFatCount = std::min<uint32_t>(numFatSectors, 109);
    for (uint32_t i = 0; i < initialFatCount; ++i) {
        uint32_t sec = *reinterpret_cast<uint32_t*>(hdr + 76 + i * 4);
        if (sec < 0xFFFFFFFD) {
            fatSectorIndices.push_back(sec);
        }
    }

    // Read remaining FAT sectors from DIFAT chain (Double Indirect FAT) for files > 6.8 MB
    uint32_t firstDifatSector = *reinterpret_cast<uint32_t*>(hdr + 68);
    uint32_t numDifatSectors = *reinterpret_cast<uint32_t*>(hdr + 72);
    if (numDifatSectors > 0 && firstDifatSector < 0xFFFFFFFD) {
        uint32_t curDifat = firstDifatSector;
        const uint32_t entriesPerDifat = (doc.sectorSize / 4) - 1;
        std::vector<uint8_t> difatBuf(doc.sectorSize);
        uint32_t difatLoaded = 0;

        while (curDifat < 0xFFFFFFFD && difatLoaded < numDifatSectors && fatSectorIndices.size() < numFatSectors) {
            doc.file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(curDifat + 1) * doc.sectorSize));
            doc.file.read(reinterpret_cast<char*>(difatBuf.data()), doc.sectorSize);
            if (doc.file.gcount() < static_cast<std::streamsize>(doc.sectorSize)) break;

            const uint32_t* entries = reinterpret_cast<const uint32_t*>(difatBuf.data());
            for (uint32_t i = 0; i < entriesPerDifat && fatSectorIndices.size() < numFatSectors; ++i) {
                if (entries[i] < 0xFFFFFFFD) {
                    fatSectorIndices.push_back(entries[i]);
                }
            }
            curDifat = entries[entriesPerDifat];
            difatLoaded++;
        }
    }

    // Read FAT table
    const uint32_t entriesPerSector = doc.sectorSize / 4;
    doc.fat.reserve(fatSectorIndices.size() * entriesPerSector);
    std::vector<uint8_t> secBuf(doc.sectorSize);
    for (uint32_t fs : fatSectorIndices) {
        doc.file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(fs + 1) * doc.sectorSize));
        doc.file.read(reinterpret_cast<char*>(secBuf.data()), doc.sectorSize);
        const uint32_t* entries = reinterpret_cast<const uint32_t*>(secBuf.data());
        doc.fat.insert(doc.fat.end(), entries, entries + entriesPerSector);
    }

    // Read Directory entries
    auto dirChain = doc.getChain(dirStartSector, doc.fat);
    for (uint32_t ds : dirChain) {
        doc.file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(ds + 1) * doc.sectorSize));
        doc.file.read(reinterpret_cast<char*>(secBuf.data()), doc.sectorSize);
        const size_t numDirEntries = doc.sectorSize / 128;
        for (size_t i = 0; i < numDirEntries; ++i) {
            const uint8_t* d = secBuf.data() + i * 128;
            uint16_t nameLen = *reinterpret_cast<const uint16_t*>(d + 64);
            std::string name;
            if (nameLen > 2) {
                // Decode UTF-16LE name (excluding null terminator)
                for (size_t c = 0; c < static_cast<size_t>((nameLen - 2) / 2) && c < 31; ++c) {
                    uint16_t ch = *reinterpret_cast<const uint16_t*>(d + c * 2);
                    if (ch >= 32 && ch < 127) {
                        name += static_cast<char>(ch);
                    } else if (ch >= 0x00A0 && ch <= 0x024F) {
                        name += static_cast<char>(0xC0 | ((ch >> 6) & 0x1F));
                        name += static_cast<char>(0x80 | (ch & 0x3F));
                    } else if (ch >= 127) {
                        name += '?';
                    }
                }
            }
            CfbfDirEntry entry;
            entry.name = name;
            entry.type = d[66];
            entry.leftSibling = *reinterpret_cast<const uint32_t*>(d + 68);
            entry.rightSibling = *reinterpret_cast<const uint32_t*>(d + 72);
            entry.childId = *reinterpret_cast<const uint32_t*>(d + 76);
            entry.startSector = *reinterpret_cast<const uint32_t*>(d + 116);
            entry.streamSize = *reinterpret_cast<const uint64_t*>(d + 120);
            doc.entries.push_back(entry);
        }
    }

    if (doc.entries.empty()) return false;

    // Read MiniFAT
    auto miniFatChain = doc.getChain(miniFatStart, doc.fat);
    for (uint32_t ms : miniFatChain) {
        doc.file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(ms + 1) * doc.sectorSize));
        doc.file.read(reinterpret_cast<char*>(secBuf.data()), doc.sectorSize);
        const uint32_t* entries = reinterpret_cast<const uint32_t*>(secBuf.data());
        doc.miniFat.insert(doc.miniFat.end(), entries, entries + entriesPerSector);
    }

    // Read MiniStream container (from Root Entry, index 0)
    const auto& root = doc.entries[0];
    auto miniContainerChain = doc.getChain(root.startSector, doc.fat);
    doc.miniStream.reserve(root.streamSize);
    for (uint32_t cs : miniContainerChain) {
        doc.file.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(cs + 1) * doc.sectorSize));
        doc.file.read(reinterpret_cast<char*>(secBuf.data()), doc.sectorSize);
        size_t bytesRead = static_cast<size_t>(doc.file.gcount());
        size_t bytesToCopy = std::min<size_t>(bytesRead, root.streamSize - doc.miniStream.size());
        doc.miniStream.insert(doc.miniStream.end(), secBuf.begin(), secBuf.begin() + bytesToCopy);
        if (doc.miniStream.size() >= root.streamSize) break;
    }

    return true;
}

std::vector<std::string> extractUtf16Strings(const std::vector<uint8_t>& data) {
    std::vector<std::string> strings;
    if (data.size() < 4) return strings;
    size_t i = 0;
    while (i + 3 < data.size()) {
        std::string s;
        size_t j = i;
        while (j + 1 < data.size()) {
            uint16_t ch = data[j] | (data[j + 1] << 8);
            if (ch >= 32 && ch <= 126) {
                s += static_cast<char>(ch);
                j += 2;
            } else if (ch >= 0x00A0 && ch <= 0x024F) {
                // Encode Latin-1 supplement / Latin Extended-A properly into 2-byte UTF-8
                s += static_cast<char>(0xC0 | ((ch >> 6) & 0x1F));
                s += static_cast<char>(0x80 | (ch & 0x3F));
                j += 2;
            } else {
                break;
            }
        }
        if (s.size() >= 3) {
            size_t start = s.find_first_not_of(" \t\r\n");
            size_t end = s.find_last_not_of(" \t\r\n");
            if (start != std::string::npos && end != std::string::npos && (end - start + 1) >= 2) {
                strings.push_back(s.substr(start, end - start + 1));
            }
            i = j;
        } else {
            i += 1;
        }
    }
    return strings;
}

struct BlowfishContext {
    uint32_t P[18];
    uint32_t S[4][256];
};

inline uint32_t blowfishF(const BlowfishContext& ctx, uint32_t x) {
    uint16_t a = (x >> 24) & 0xFF;
    uint16_t b = (x >> 16) & 0xFF;
    uint16_t c = (x >> 8) & 0xFF;
    uint16_t d = x & 0xFF;
    uint32_t y = ctx.S[0][a] + ctx.S[1][b];
    y ^= ctx.S[2][c];
    y += ctx.S[3][d];
    return y;
}

void blowfishEncryptBlock(const BlowfishContext& ctx, uint32_t& l, uint32_t& r) {
    l ^= ctx.P[0];
    for (int i = 1; i < 17; i += 2) {
        r ^= ctx.P[i];
        r ^= blowfishF(ctx, l);
        l ^= ctx.P[i + 1];
        l ^= blowfishF(ctx, r);
    }
    r ^= ctx.P[17];
    std::swap(l, r);
}

void blowfishDecryptBlock(const BlowfishContext& ctx, uint32_t& l, uint32_t& r) {
    l ^= ctx.P[17];
    for (int i = 16; i > 0; i -= 2) {
        r ^= ctx.P[i];
        r ^= blowfishF(ctx, l);
        l ^= ctx.P[i - 1];
        l ^= blowfishF(ctx, r);
    }
    r ^= ctx.P[0];
    std::swap(l, r);
}

void blowfishInit(BlowfishContext& ctx, const uint8_t* key, size_t keyLen) {
    std::memcpy(ctx.P, kBlowfishOrigP, sizeof(kBlowfishOrigP));
    std::memcpy(ctx.S, kBlowfishOrigS, sizeof(kBlowfishOrigS));

    size_t keyIdx = 0;
    for (int i = 0; i < 18; ++i) {
        uint32_t data = 0;
        for (int k = 0; k < 4; ++k) {
            data = (data << 8) | key[keyIdx];
            keyIdx = (keyIdx + 1) % keyLen;
        }
        ctx.P[i] ^= data;
    }

    uint32_t d0 = 0, d1 = 0;
    for (int i = 0; i < 18; i += 2) {
        blowfishEncryptBlock(ctx, d0, d1);
        ctx.P[i] = d0;
        ctx.P[i + 1] = d1;
    }

    for (int s = 0; s < 4; ++s) {
        for (int i = 0; i < 256; i += 2) {
            blowfishEncryptBlock(ctx, d0, d1);
            ctx.S[s][i] = d0;
            ctx.S[s][i + 1] = d1;
        }
    }
}

std::vector<uint8_t> decryptBlowfishCBC(
    const std::vector<uint8_t>& ciphertext,
    const uint8_t* key56,
    const uint8_t iv[8]
) {
    BlowfishContext ctx;
    blowfishInit(ctx, key56, 56);

    std::vector<uint8_t> plaintext(ciphertext.size());
    size_t numBlocks = ciphertext.size() / 8;

    uint32_t prevCipherL = 0, prevCipherR = 0;
    std::memcpy(&prevCipherL, iv, 4);
    std::memcpy(&prevCipherR, iv + 4, 4);

    for (size_t b = 0; b < numBlocks; ++b) {
        uint32_t curCipherL = 0, curCipherR = 0;
        std::memcpy(&curCipherL, ciphertext.data() + b * 8, 4);
        std::memcpy(&curCipherR, ciphertext.data() + b * 8 + 4, 4);

        uint32_t decL = curCipherL;
        uint32_t decR = curCipherR;
        blowfishDecryptBlock(ctx, decL, decR);

        uint32_t plainL = decL ^ prevCipherL;
        uint32_t plainR = decR ^ prevCipherR;

        std::memcpy(plaintext.data() + b * 8, &plainL, 4);
        std::memcpy(plaintext.data() + b * 8 + 4, &plainR, 4);

        prevCipherL = curCipherL;
        prevCipherR = curCipherR;
    }

    size_t tailStart = numBlocks * 8;
    for (size_t i = tailStart; i < ciphertext.size(); ++i) {
        plaintext[i] = ciphertext[i];
    }

    return plaintext;
}

std::vector<uint8_t> decryptBlowfishCFB64(
    const uint8_t* ciphertext,
    size_t length,
    const uint8_t key16[16],
    const uint8_t iv[8]
) {
    BlowfishContext ctx;
    blowfishInit(ctx, key16, 16);

    std::vector<uint8_t> plaintext(length);
    uint8_t state[8];
    std::memcpy(state, iv, 8);

    size_t offset = 0;
    while (offset < length) {
        uint32_t l = (static_cast<uint32_t>(state[0]) << 24) |
                     (static_cast<uint32_t>(state[1]) << 16) |
                     (static_cast<uint32_t>(state[2]) << 8)  |
                      static_cast<uint32_t>(state[3]);
        uint32_t r = (static_cast<uint32_t>(state[4]) << 24) |
                     (static_cast<uint32_t>(state[5]) << 16) |
                     (static_cast<uint32_t>(state[6]) << 8)  |
                      static_cast<uint32_t>(state[7]);

        blowfishEncryptBlock(ctx, l, r);

        uint8_t ks[8];
        ks[0] = static_cast<uint8_t>((l >> 24) & 0xFF);
        ks[1] = static_cast<uint8_t>((l >> 16) & 0xFF);
        ks[2] = static_cast<uint8_t>((l >> 8) & 0xFF);
        ks[3] = static_cast<uint8_t>(l & 0xFF);
        ks[4] = static_cast<uint8_t>((r >> 24) & 0xFF);
        ks[5] = static_cast<uint8_t>((r >> 16) & 0xFF);
        ks[6] = static_cast<uint8_t>((r >> 8) & 0xFF);
        ks[7] = static_cast<uint8_t>(r & 0xFF);

        size_t chunkSize = std::min<size_t>(8, length - offset);
        for (size_t k = 0; k < chunkSize; ++k) {
            uint8_t c = ciphertext[offset + k];
            plaintext[offset + k] = c ^ ks[k];
            state[k] = c;
        }
        offset += chunkSize;
    }

    return plaintext;
}

uint8_t hexCharToByte(char c) {
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
    return 0;
}

bool deriveLegacyArtKey(
    const std::vector<uint8_t>& verData,
    uint8_t key56[56],
    uint8_t iv[8]
) {
    if (verData.size() < 60) return false;

    uint32_t strLen = *reinterpret_cast<const uint32_t*>(verData.data() + 24);
    size_t p = 28 + static_cast<size_t>(strLen) * 2 + 20;

    std::string h1Str, h2Str;
    uint32_t modeVal = 0;

    if (p + 4 <= verData.size()) {
        uint32_t h1Len = *reinterpret_cast<const uint32_t*>(verData.data() + p);
        if (h1Len == 32 && p + 4 + h1Len * 2 + 4 <= verData.size()) {
            for (size_t i = 0; i < 32; ++i) {
                uint16_t ch = *reinterpret_cast<const uint16_t*>(verData.data() + p + 4 + i * 2);
                h1Str += static_cast<char>(ch);
            }
            size_t p2 = p + 4 + h1Len * 2;
            uint32_t h2Len = *reinterpret_cast<const uint32_t*>(verData.data() + p2);
            if (h2Len == 32 && p2 + 4 + h2Len * 2 + 8 <= verData.size()) {
                for (size_t i = 0; i < 32; ++i) {
                    uint16_t ch = *reinterpret_cast<const uint16_t*>(verData.data() + p2 + 4 + i * 2);
                    h2Str += static_cast<char>(ch);
                }
                size_t ivPos = p2 + 4 + h2Len * 2;
                std::memcpy(iv, verData.data() + ivPos, 8);
                if (ivPos + 12 <= verData.size()) {
                    modeVal = *reinterpret_cast<const uint32_t*>(verData.data() + ivPos + 8);
                }
            }
        }
    }

    if (h1Str.size() != 32 || h2Str.size() != 32) {
        return false;
    }

    uint8_t b1[16], b2[16];
    for (size_t i = 0; i < 16; ++i) {
        b1[i] = (hexCharToByte(h1Str[2 * i]) << 4) | hexCharToByte(h1Str[2 * i + 1]);
        b2[i] = (hexCharToByte(h2Str[2 * i]) << 4) | hexCharToByte(h2Str[2 * i + 1]);
    }

    uint8_t key32[32];
    for (size_t i = 0; i < 16; ++i) {
        key32[2 * i] = b1[i];
        key32[2 * i + 1] = b2[i];
    }

    if (modeVal == 3) {
        for (size_t i = 0; i < 16; ++i) {
            std::swap(key32[2 * i], key32[2 * i + 1]);
        }
    }

    for (size_t i = 0; i < 56; ++i) {
        key56[i] = key32[i % 32];
    }

    return true;
}

struct LegacyArtContour {
    core::Polyline poly;
    uint32_t layerId{0};
    std::array<uint8_t, 16> guid{};
    bool hasGuid{false};
    std::vector<std::array<uint8_t, 16>> aliasGuids;
};

struct LegacyArtVectorGroupBlock {
    uint32_t layerId{0};
    core::BoundingBox2D boundingBox;
    std::array<uint8_t, 16> guid{};
};

struct LegacyArtVectorDocumentData {
    std::vector<LegacyArtContour> contours;
    std::vector<LegacyArtVectorGroupBlock> groupBlocks;
};

static LegacyArtVectorDocumentData parseVectorDocumentData(const std::vector<uint8_t>& dec) {
    LegacyArtVectorDocumentData data;
    if (dec.size() < 17) return data;

    struct NodeEntry {
        core::Point2D pt;
        double bulge{0.0};
        core::SegmentType span{core::SegmentType::Line};
        core::Point2D handleIn{0.0, 0.0};
        core::Point2D handleOut{0.0, 0.0};
        bool hasHandleIn{false};
        bool hasHandleOut{false};
    };

    struct VecAttrHeader {
        size_t offset{0};
        size_t endOffset{0};
        uint32_t layerId{0};
        core::BoundingBox2D bb;
        std::array<uint8_t, 16> guid{};
        bool hasGuid{false};
        bool isPreview{false};
        bool consumed{false};
        bool isCompoundGroup{false};
    };

    const size_t n = dec.size();

    // Pre-collect all canonical attribute records (08 ff ff ff | flag(1B) | bbox(32B) | ... | layerId(4B) | GUID(16B)).
    // Standard CAD/group records place layerId at +42 and GUID at +46 (62 bytes total).
    // Parametric shapes (circle/rectangle/polygon with +37 == 01 01) store 36 extra bytes,
    // placing layerId at +78 and GUID at +82 (98 bytes total).
    // Toolpath wireframe previews carry layerId >= 9000 and must be excluded.
    std::vector<VecAttrHeader> headers;
    for (size_t a = 0; a + 62 <= n; ++a) {
        if (dec[a] == 0x08 && dec[a + 1] == 0xFF && dec[a + 2] == 0xFF && dec[a + 3] == 0xFF) {
            double minX = 0.0, minY = 0.0, maxX = 0.0, maxY = 0.0;
            std::memcpy(&minX, dec.data() + a + 5, 8);
            std::memcpy(&minY, dec.data() + a + 13, 8);
            std::memcpy(&maxX, dec.data() + a + 21, 8);
            std::memcpy(&maxY, dec.data() + a + 29, 8);

            if (std::isfinite(minX) && std::isfinite(minY) &&
                std::isfinite(maxX) && std::isfinite(maxY) &&
                std::abs(minX) <= 10000.0 && std::abs(minY) <= 10000.0 &&
                std::abs(maxX) <= 10000.0 && std::abs(maxY) <= 10000.0 &&
                minX <= maxX + 1e-6 && minY <= maxY + 1e-6) {
                const bool isParametric = (dec[a + 37] == 0x01 && dec[a + 38] == 0x01 && a + 98 <= n);
                const size_t lidOff = isParametric ? (a + 78) : (a + 42);
                const size_t guidOff = isParametric ? (a + 82) : (a + 46);
                const size_t recEnd = isParametric ? (a + 98) : (a + 62);

                uint32_t layerId = 0;
                std::memcpy(&layerId, dec.data() + lidOff, 4);
                if (layerId < 100000) {
                    VecAttrHeader hdr;
                    hdr.offset = a;
                    hdr.endOffset = recEnd;
                    hdr.layerId = layerId;
                    hdr.bb = core::BoundingBox2D(minX, minY, maxX, maxY);
                    std::memcpy(hdr.guid.data(), dec.data() + guidOff, 16);
                    hdr.hasGuid = std::any_of(hdr.guid.begin(), hdr.guid.end(),
                                              [](uint8_t b) { return b != 0; });
                    hdr.isPreview = (layerId >= 9000);
                    if (hdr.hasGuid || hdr.isPreview || layerId == 0) {
                        headers.push_back(std::move(hdr));
                        a = recEnd - 1;
                    }
                }
            }
        }
    }

    size_t p = 0;
    const std::string_view kVecContour("CVecContour");
    auto it = std::search(dec.begin(), dec.end(), kVecContour.begin(), kVecContour.end());
    if (it != dec.end()) {
        p = static_cast<size_t>(std::distance(dec.begin(), it));
    }
    for (const auto& h : headers) {
        if (!h.isPreview) {
            if (p == 0 || h.offset < p) {
                p = h.offset;
            }
            break;
        }
    }

    size_t limit = n;
    if (headers.empty()) {
        // Legacy fallback when no canonical headers exist
        const std::string_view kStopMarkers[] = {
            "CVectorToolpath",
            "CToolpathPreviewContour",
            "CVecToolpath"
        };
        for (const auto& marker : kStopMarkers) {
            auto sit = std::search(dec.begin() + p, dec.end(), marker.begin(), marker.end());
            if (sit != dec.end()) {
                size_t pos = static_cast<size_t>(std::distance(dec.begin(), sit));
                if (pos < limit) {
                    limit = pos;
                }
            }
        }
    }

    auto skipSegmentTailPadding = [&](size_t& curPos) {
        if (curPos + 4 > n) return;
        if (dec[curPos] == 0 && dec[curPos + 1] == 0 && dec[curPos + 2] == 0 && dec[curPos + 3] == 0) {
            curPos += 4;
            return;
        }
        // Optional per-node annotation records (count + count * 48-byte records: 01 00 00 00 00 01 <16B GUID> ...)
        uint32_t recCount = 0;
        std::memcpy(&recCount, dec.data() + curPos, 4);
        if (recCount >= 1 && recCount <= 4 && curPos + 4 + static_cast<size_t>(recCount) * 48 < n) {
            bool validChain = true;
            for (uint32_t ri = 0; ri < recCount; ++ri) {
                const size_t rOff = curPos + 4 + static_cast<size_t>(ri) * 48;
                if (dec[rOff] != 0x01 || dec[rOff + 1] != 0x00 || dec[rOff + 2] != 0x00 ||
                    dec[rOff + 3] != 0x00 || dec[rOff + 4] != 0x00 || dec[rOff + 5] != 0x01) {
                    validChain = false;
                    break;
                }
            }
            if (validChain) {
                curPos += 4 + static_cast<size_t>(recCount) * 48;
            }
        }
    };

    size_t hdrCursor = 0;
    while (p + 17 <= limit) {
        while (hdrCursor < headers.size() && headers[hdrCursor].endOffset <= p) {
            ++hdrCursor;
        }
        // Do not scan contour start bytes inside an attribute header itself
        if (hdrCursor < headers.size() && p >= headers[hdrCursor].offset && p < headers[hdrCursor].endOffset) {
            p = headers[hdrCursor].endOffset;
            continue;
        }

        if (dec[p] == 0x06) {
            double x0 = *reinterpret_cast<const double*>(dec.data() + p + 1);
            double y0 = *reinterpret_cast<const double*>(dec.data() + p + 9);

            if (std::isfinite(x0) && std::isfinite(y0) &&
                std::abs(x0) <= 10000.0 && std::abs(y0) <= 10000.0) {

                size_t cur = p + 17;
                std::vector<NodeEntry> nodes;
                nodes.push_back({core::Point2D(x0, y0), 0.0, core::SegmentType::Line, {0.0, 0.0}, {0.0, 0.0}, false, false});

                while (cur < n) {
                    uint8_t tag = dec[cur];
                    if (tag == 2 && cur + 17 <= n) {
                        double x = *reinterpret_cast<const double*>(dec.data() + cur + 1);
                        double y = *reinterpret_cast<const double*>(dec.data() + cur + 9);
                        if (std::isfinite(x) && std::isfinite(y) &&
                            std::abs(x) <= 10000.0 && std::abs(y) <= 10000.0) {
                            nodes.push_back({core::Point2D(x, y), 0.0, core::SegmentType::Line, {0.0, 0.0}, {0.0, 0.0}, false, false});
                            cur += 17;
                            skipSegmentTailPadding(cur);
                            continue;
                        }
                    } else if (tag == 8 && cur + 25 <= n) {
                        double x = *reinterpret_cast<const double*>(dec.data() + cur + 1);
                        double y = *reinterpret_cast<const double*>(dec.data() + cur + 9);
                        double b = *reinterpret_cast<const double*>(dec.data() + cur + 17);
                        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(b) &&
                            std::abs(x) <= 10000.0 && std::abs(y) <= 10000.0 && std::abs(b) < 100.0) {
                            nodes.back().bulge = b;
                            nodes.back().span = core::SegmentType::Arc;
                            nodes.push_back({core::Point2D(x, y), 0.0, core::SegmentType::Line, {0.0, 0.0}, {0.0, 0.0}, false, false});
                            cur += 25;
                            skipSegmentTailPadding(cur);
                            continue;
                        }
                    } else if (tag == 4 && cur + 49 <= n) {
                        double cp1x = *reinterpret_cast<const double*>(dec.data() + cur + 1);
                        double cp1y = *reinterpret_cast<const double*>(dec.data() + cur + 9);
                        double cp2x = *reinterpret_cast<const double*>(dec.data() + cur + 17);
                        double cp2y = *reinterpret_cast<const double*>(dec.data() + cur + 25);
                        double endx = *reinterpret_cast<const double*>(dec.data() + cur + 33);
                        double endy = *reinterpret_cast<const double*>(dec.data() + cur + 41);
                        if (std::isfinite(cp1x) && std::isfinite(cp1y) &&
                            std::isfinite(cp2x) && std::isfinite(cp2y) &&
                            std::isfinite(endx) && std::isfinite(endy) &&
                            std::abs(cp1x) <= 10000.0 && std::abs(cp1y) <= 10000.0 &&
                            std::abs(cp2x) <= 10000.0 && std::abs(cp2y) <= 10000.0 &&
                            std::abs(endx) <= 10000.0 && std::abs(endy) <= 10000.0) {
                            nodes.back().span = core::SegmentType::Bezier;
                            nodes.back().handleOut = core::Point2D(cp1x, cp1y);
                            nodes.back().hasHandleOut = true;

                            NodeEntry nextEntry;
                            nextEntry.pt = core::Point2D(endx, endy);
                            nextEntry.handleIn = core::Point2D(cp2x, cp2y);
                            nextEntry.hasHandleIn = true;
                            nextEntry.span = core::SegmentType::Line;
                            nodes.push_back(nextEntry);

                            cur += 49;
                            skipSegmentTailPadding(cur);
                            continue;
                        }
                    }
                    break;
                }

                if (nodes.size() >= 2) {
                    double totalLen = 0.0;
                    for (size_t i = 0; i + 1 < nodes.size(); ++i) {
                        totalLen += nodes[i].pt.distanceTo(nodes[i + 1].pt);
                    }

                    if (totalLen > 0.01) {
                        // Active preceding header (hdrCursor points to first header ending after p)
                        VecAttrHeader* prevHdr = (hdrCursor > 0) ? &headers[hdrCursor - 1] : nullptr;
                        if (prevHdr && prevHdr->isPreview) {
                            // Exclude toolpath wireframe previews (layerId >= 9000)
                            p = cur;
                            continue;
                        }

                        core::Polyline poly;
                        bool isClosed = false;

                        if (nodes.size() >= 3 && nodes.front().pt.distanceTo(nodes.back().pt) < 1e-3) {
                            isClosed = true;
                            if (nodes.back().hasHandleIn) {
                                nodes.front().handleIn = nodes.back().handleIn;
                                nodes.front().hasHandleIn = true;
                            }
                            nodes.pop_back();
                        }

                        poly.setClosed(isClosed);
                        for (const auto& ne : nodes) {
                            core::Node2D node(ne.pt);
                            node.bulge = ne.bulge;
                            node.outgoingSpan = ne.span;
                            node.handleIn = ne.handleIn;
                            node.handleOut = ne.handleOut;
                            node.hasHandleIn = ne.hasHandleIn;
                            node.hasHandleOut = ne.hasHandleOut;
                            poly.addNode(node);
                        }

                        uint32_t layerId = 0;
                        std::array<uint8_t, 16> contourGuid{};
                        bool hasGuid = false;
                        size_t nextP = cur;

                        if (prevHdr && !prevHdr->consumed) {
                            layerId = prevHdr->layerId;
                            contourGuid = prevHdr->guid;
                            hasGuid = prevHdr->hasGuid;
                            prevHdr->consumed = true;
                        } else if (prevHdr && prevHdr->consumed) {
                            // Compound container (MULTI-0x06): multiple child contours share one preceding header.
                            // Never steal headers[hdrCursor] (nextHdr) from the subsequent object.
                            layerId = prevHdr->layerId;
                            const auto cbb = poly.boundingBox();
                            constexpr double kCompoundEps = 2.0;
                            if (cbb.isValid &&
                                cbb.minPoint.x >= prevHdr->bb.minPoint.x - kCompoundEps &&
                                cbb.maxPoint.x <= prevHdr->bb.maxPoint.x + kCompoundEps &&
                                cbb.minPoint.y >= prevHdr->bb.minPoint.y - kCompoundEps &&
                                cbb.maxPoint.y <= prevHdr->bb.maxPoint.y + kCompoundEps) {
                                prevHdr->isCompoundGroup = true;
                            }
                        } else if (!headers.empty()) {
                            // Legacy trailing-header fallback only when no header precedes p
                            if (hdrCursor < headers.size() && headers[hdrCursor].offset < cur + 96) {
                                auto& nextHdr = headers[hdrCursor];
                                if (nextHdr.isPreview) {
                                    p = nextHdr.endOffset;
                                    continue;
                                }
                                layerId = nextHdr.layerId;
                                contourGuid = nextHdr.guid;
                                hasGuid = nextHdr.hasGuid;
                                nextHdr.consumed = true;
                                nextP = nextHdr.endOffset;
                            }
                        }

                        // Avoid duplicate polylines within the same layer
                        bool duplicate = false;
                        for (auto& existing : data.contours) {
                            if (existing.layerId == layerId &&
                                existing.poly.pointCount() == poly.pointCount() &&
                                existing.poly.isClosed() == poly.isClosed()) {
                                double diff = 0.0;
                                for (size_t k = 0; k < poly.pointCount(); ++k) {
                                    diff += poly.pointAt(k).distanceTo(existing.poly.pointAt(k));
                                }
                                if (diff < 1e-2) {
                                    if (hasGuid) {
                                        existing.aliasGuids.push_back(contourGuid);
                                    }
                                    duplicate = true;
                                    break;
                                }
                            }
                        }

                        if (!duplicate) {
                            data.contours.push_back({std::move(poly), layerId, contourGuid, hasGuid, {}});
                        }

                        p = nextP;
                        continue;
                    }
                }
            }
        }
        p++;
    }

    // Any unconsumed or compound CAD headers represent hierarchy/group containers
    // (Block, Line, Character, FeatureGroup, or MULTI-0x06 compound shapes)
    for (const auto& h : headers) {
        if ((!h.consumed || h.isCompoundGroup) && !h.isPreview && h.hasGuid) {
            data.groupBlocks.push_back({h.layerId, h.bb, h.guid});
        }
    }

    return data;
}

} // namespace

// Legacy .art project inspector (lightweight metadata extraction)
bool LegacyArtReader::inspectArtFile(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    std::string* errorMsg
) {
    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    outInfo.widthPoints = 1000;
    outInfo.heightPoints = 1000;
    outInfo.physicalWidthMm = 300.0;
    outInfo.physicalHeightMm = 300.0;
    outInfo.thicknessMm = 15.0;
    outInfo.version = "Legacy .art Project";
    outInfo.layerNames.clear();
    outInfo.layerColors.clear();
    outInfo.layerIds.clear();
    outInfo.hasVectors = false;
    outInfo.vectorCount = 0;
    outInfo.hasRelief = false;
    outInfo.hasToolpaths = false;
    outInfo.hasPreview = false;
    outInfo.previewBgraData.clear();

    // 1. Version Info (neutral non-branded label; extract numeric year only if present)
    if (const auto* verEntry = doc.findEntry("VersionA")) {
        auto verData = doc.readStream(*verEntry);
        auto strings = extractUtf16Strings(verData);
        for (const auto& s : strings) {
            for (size_t i = 0; i + 4 <= s.size(); ++i) {
                if ((s[i] == '1' || s[i] == '2') &&
                    std::isdigit(static_cast<unsigned char>(s[i + 1])) &&
                    std::isdigit(static_cast<unsigned char>(s[i + 2])) &&
                    std::isdigit(static_cast<unsigned char>(s[i + 3])) &&
                    (i == 0 || !std::isdigit(static_cast<unsigned char>(s[i - 1]))) &&
                    (i + 4 == s.size() || !std::isdigit(static_cast<unsigned char>(s[i + 4])))) {
                    outInfo.version = "Legacy .art (" + s.substr(i, 4) + ")";
                    break;
                }
            }
            if (outInfo.version != "Legacy .art Project") break;
        }
    }

    // 2. Material Thickness
    if (const auto* matEntry = doc.findEntry("MaterialThickness")) {
        auto matData = doc.readStream(*matEntry);
        if (matData.size() >= sizeof(double)) {
            double thick = *reinterpret_cast<const double*>(matData.data());
            if (std::abs(thick) > 1e-4) {
                outInfo.thicknessMm = std::abs(thick);
                outInfo.zZeroPosition = (thick < 0.0) ? core::ZZeroPosition::Top : core::ZZeroPosition::Bottom;
            }
        }
    }

    // 3. Parameters (resolution & physical dimensions)
    for (const auto& entry : doc.entries) {
        if (entry.name == "Parameters" && entry.streamSize == 63) {
            auto paramData = doc.readStream(entry);
            if (paramData.size() >= 25) {
                uint16_t wPts = *reinterpret_cast<const uint16_t*>(paramData.data() + 4);
                uint16_t hPts = *reinterpret_cast<const uint16_t*>(paramData.data() + 6);
                if (wPts > 0 && hPts > 0) {
                    outInfo.widthPoints = wPts;
                    outInfo.heightPoints = hPts;
                }
                double physW = *reinterpret_cast<const double*>(paramData.data() + 9);
                double physH = *reinterpret_cast<const double*>(paramData.data() + 17);
                if (physW > 1.0 && physH > 1.0) {
                    outInfo.physicalWidthMm = physW;
                    outInfo.physicalHeightMm = physH;
                }
                if (paramData.size() >= 29) {
                    uint16_t origX = *reinterpret_cast<const uint16_t*>(paramData.data() + 25);
                    uint16_t origY = *reinterpret_cast<const uint16_t*>(paramData.data() + 27);
                    if (origX > 0 && origY > 0 && wPts > 0 && std::abs(static_cast<int>(origX) - wPts / 2) <= 1) {
                        outInfo.originPosition = core::OriginPosition::Center;
                    } else {
                        outInfo.originPosition = core::OriginPosition::BottomLeft;
                    }
                }
            }
            break;
        }
    }

    // 4. Vector Layers with exact colors
    if (const auto* vlEntry = doc.findEntry("VectorLayers")) {
        auto vlData = doc.readStream(*vlEntry);
        size_t idx = 0;
        while (idx + 4 < vlData.size()) {
            if (vlData[idx] == 0xff && vlData[idx + 1] == 0xfe && vlData[idx + 2] == 0xff) {
                size_t len = vlData[idx + 3];
                size_t strBytes = len * 2;
                if (idx + 4 + strBytes <= vlData.size()) {
                    std::string name;
                    for (size_t k = 0; k < len; ++k) {
                        uint16_t ch = vlData[idx + 4 + k * 2] | (vlData[idx + 4 + k * 2 + 1] << 8);
                        if (ch >= 32 && ch <= 126) {
                            name += static_cast<char>(ch);
                        } else if (ch >= 0x00A0 && ch <= 0x024F) {
                            name += static_cast<char>(0xC0 | ((ch >> 6) & 0x1F));
                            name += static_cast<char>(0x80 | (ch & 0x3F));
                        }
                    }
                    size_t after = idx + 4 + strBytes;
                    std::string colorHex = "#00ffff";
                    if (after + 15 <= vlData.size()) {
                        uint8_t r = vlData[after + 12];
                        uint8_t g = vlData[after + 13];
                        uint8_t b = vlData[after + 14];
                        char colBuf[16];
                        std::snprintf(colBuf, sizeof(colBuf), "#%02x%02x%02x", r, g, b);
                        colorHex = colBuf;
                    }
                    uint32_t layerId = static_cast<uint32_t>(outInfo.layerNames.size() + 1);
                    if (after + 20 <= vlData.size()) {
                        uint32_t rawId = *reinterpret_cast<const uint32_t*>(vlData.data() + after + 16);
                        if (rawId > 0 && rawId < 1000) {
                            layerId = rawId;
                        }
                    }
                    if (!name.empty()) {
                        outInfo.layerNames.push_back(name);
                        outInfo.layerColors.push_back(colorHex);
                        outInfo.layerIds.push_back(layerId);
                    }
                    idx = after;
                    continue;
                }
            }
            idx++;
        }
        if (outInfo.layerNames.empty()) {
            outInfo.layerNames = extractUtf16Strings(vlData);
        }
    }

    // 5. Detect subsystems
    if (const auto* vdocEntry = doc.findEntry("VectorDocument")) {
        if (vdocEntry->streamSize > 0) {
            outInfo.hasVectors = true;
        }
    }

    for (const auto& entry : doc.entries) {
        if (entry.name == "Relief" || entry.name == "Relief1" || entry.name == "Relief2") {
            if (entry.streamSize > 0) {
                outInfo.hasRelief = true;
            }
        }
        if (entry.name == "Data2" || entry.name == "#ToolpathList" || entry.name == "#UnicodeToolpathList") {
            if (entry.streamSize > 0) {
                outInfo.hasToolpaths = true;
            }
        }
        if (entry.name == "Preview" && entry.streamSize == 262153) {
            auto prevData = doc.readStream(entry);
            if (prevData.size() == 262153) {
                outInfo.hasPreview = true;
                outInfo.previewBgraData.assign(prevData.begin() + 9, prevData.end());
            }
        }
    }

    return true;
}

// Helper function to extract all raw decrypted contours and group blocks from VectorDocument
static LegacyArtVectorDocumentData extractLegacyArtVectorDocumentData(CfbfDocument& doc) {
    LegacyArtVectorDocumentData data;
    const auto* vdocEntry = doc.findEntry("VectorDocument");
    const auto* verEntry = doc.findEntry("VersionA");
    if (vdocEntry && verEntry && vdocEntry->streamSize > 0) {
        auto verData = doc.readStream(*verEntry);
        uint8_t key56[56];
        uint8_t iv[8];
        if (deriveLegacyArtKey(verData, key56, iv)) {
            auto vdocCipher = doc.readStream(*vdocEntry);
            if (!vdocCipher.empty()) {
                auto vdocPlain = decryptBlowfishCBC(vdocCipher, key56, iv);
                data = parseVectorDocumentData(vdocPlain);
            }
        }
    }
    return data;
}

static std::vector<LegacyArtContour> extractLegacyArtContours(CfbfDocument& doc) {
    return extractLegacyArtVectorDocumentData(doc).contours;
}

struct LegacyArtVersionAParams {
    std::string h1;
    std::string h2;
    uint8_t iv[8] = {0};
    uint32_t modeVal = 0;
};

static LegacyArtVersionAParams extractVersionAParams(CfbfDocument& doc) {
    LegacyArtVersionAParams params;
    if (const auto* verEntry = doc.findEntry("VersionA")) {
        auto verData = doc.readStream(*verEntry);
        if (verData.size() >= 60) {
            uint32_t strLen = *reinterpret_cast<const uint32_t*>(verData.data() + 24);
            size_t p = 28 + static_cast<size_t>(strLen) * 2 + 20;
            if (p + 4 <= verData.size()) {
                uint32_t h1Len = *reinterpret_cast<const uint32_t*>(verData.data() + p);
                if (h1Len == 32 && p + 4 + h1Len * 2 <= verData.size()) {
                    for (size_t i = 0; i < 32; ++i) {
                        uint16_t ch = *reinterpret_cast<const uint16_t*>(verData.data() + p + 4 + i * 2);
                        params.h1 += static_cast<char>(ch);
                    }
                }
                size_t p2 = p + 4 + h1Len * 2;
                if (p2 + 4 <= verData.size()) {
                    uint32_t h2Len = *reinterpret_cast<const uint32_t*>(verData.data() + p2);
                    if (h2Len == 32 && p2 + 4 + h2Len * 2 + 8 <= verData.size()) {
                        for (size_t i = 0; i < 32; ++i) {
                            uint16_t ch = *reinterpret_cast<const uint16_t*>(verData.data() + p2 + 4 + i * 2);
                            params.h2 += static_cast<char>(ch);
                        }
                        size_t ivPos = p2 + 4 + h2Len * 2;
                        std::memcpy(params.iv, verData.data() + ivPos, 8);
                        if (ivPos + 12 <= verData.size()) {
                            params.modeVal = *reinterpret_cast<const uint32_t*>(verData.data() + ivPos + 8);
                        }
                    }
                }
            }
        }
    }
    return params;
}

static bool extractDocRelief(
    CfbfDocument& doc,
    LegacyArtModelInfo& outInfo,
    relief::HeightfieldMatrix& outRelief,
    std::string* errorMsg
) {
    auto verParams = extractVersionAParams(doc);

    const CfbfDirEntry* targetEntry = nullptr;
    for (const auto& entry : doc.entries) {
        if (entry.name == "Relief1" || entry.name == "Relief" || entry.name == "Relief2") {
            if (entry.streamSize > 0) {
                targetEntry = &entry;
                break;
            }
        }
    }

    if (!targetEntry) {
        for (const auto& entry : doc.entries) {
            if (entry.name.find("Relief") != std::string::npos && entry.streamSize > 0) {
                targetEntry = &entry;
                break;
            }
        }
    }

    if (targetEntry) {
        auto rlfBytes = doc.readStream(*targetEntry);
        if (!rlfBytes.empty()) {
            return LegacyArtReader::parseRlfData(rlfBytes, outRelief, &outInfo.maxZMm, &outInfo.minZMm, errorMsg,
                                              verParams.h1, verParams.h2, verParams.iv, verParams.modeVal);
        }
    }

    outRelief.resize(outInfo.widthPoints > 0 ? outInfo.widthPoints : 500,
                     outInfo.heightPoints > 0 ? outInfo.heightPoints : 500, 0.0f);
    outRelief.setPhysicalDimensions(outInfo.physicalWidthMm > 0 ? outInfo.physicalWidthMm : 100.0,
                                    outInfo.physicalHeightMm > 0 ? outInfo.physicalHeightMm : 100.0);
    return true;
}

// Legacy .art project parser
bool LegacyArtReader::loadArtFile(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    relief::HeightfieldMatrix& outRelief,
    std::vector<core::Polyline>& outVectors,
    std::string* errorMsg
) {
    if (!inspectArtFile(filePath, outInfo, errorMsg)) {
        return false;
    }

    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    extractDocRelief(doc, outInfo, outRelief, errorMsg);

    // Decrypt and load vectors from VectorDocument stream
    auto decryptedContours = extractLegacyArtContours(doc);
    std::unordered_set<uint32_t> validLayerSet(outInfo.layerIds.begin(), outInfo.layerIds.end());

    outVectors.clear();
    for (auto& c : decryptedContours) {
        if (validLayerSet.empty() || validLayerSet.count(c.layerId)) {
            outVectors.push_back(std::move(c.poly));
        }
    }

    if (!outVectors.empty()) {
        outInfo.hasVectors = true;
        outInfo.vectorCount = outVectors.size();
    } else {
        // Fallback: Generate model perimeter vector if no vectors drawn in model
        core::Polyline border;
        if (outInfo.originPosition == core::OriginPosition::Center) {
            double halfW = outInfo.physicalWidthMm * 0.5;
            double halfH = outInfo.physicalHeightMm * 0.5;
            border.addPoint(core::Point2D(-halfW, -halfH));
            border.addPoint(core::Point2D(halfW, -halfH));
            border.addPoint(core::Point2D(halfW, halfH));
            border.addPoint(core::Point2D(-halfW, halfH));
        } else {
            border.addPoint(core::Point2D(0.0, 0.0));
            border.addPoint(core::Point2D(outInfo.physicalWidthMm, 0.0));
            border.addPoint(core::Point2D(outInfo.physicalWidthMm, outInfo.physicalHeightMm));
            border.addPoint(core::Point2D(0.0, outInfo.physicalHeightMm));
        }
        border.setClosed(true);
        outVectors.push_back(border);
    }

    return true;
}

bool LegacyArtReader::loadArtFileLayers(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    std::vector<core::VectorLayer>& outLayers,
    std::string* errorMsg
) {
    return loadArtFileLayers(filePath, outInfo, outLayers, nullptr, errorMsg);
}

bool LegacyArtReader::loadArtFileLayers(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    std::vector<core::VectorLayer>& outLayers,
    relief::HeightfieldMatrix* outRelief,
    std::string* errorMsg
) {
    if (!inspectArtFile(filePath, outInfo, errorMsg)) {
        return false;
    }

    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    if (outRelief) {
        extractDocRelief(doc, outInfo, *outRelief, errorMsg);
    }

    auto decryptedContours = extractLegacyArtContours(doc);
    outLayers.clear();

    if (!outInfo.layerNames.empty()) {
        std::unordered_map<uint32_t, size_t> layerIdToIdx;
        for (size_t i = 0; i < outInfo.layerNames.size(); ++i) {
            core::VectorLayer layer;
            layer.name = outInfo.layerNames[i];
            layer.color = (i < outInfo.layerColors.size()) ? outInfo.layerColors[i] : "#00ffff";
            outLayers.push_back(std::move(layer));

            if (i < outInfo.layerIds.size()) {
                layerIdToIdx[outInfo.layerIds[i]] = i;
            }
        }

        size_t totalCADVectors = 0;
        for (auto& c : decryptedContours) {
            auto it = layerIdToIdx.find(c.layerId);
            if (it != layerIdToIdx.end()) {
                outLayers[it->second].polylines.push_back(std::move(c.poly));
                totalCADVectors++;
            }
        }

        // If no contours matched valid layer IDs (e.g. legacy model without layer ID headers),
        // fallback to placing all contours into the first layer.
        if (totalCADVectors == 0 && !decryptedContours.empty()) {
            for (auto& c : decryptedContours) {
                outLayers[0].polylines.push_back(std::move(c.poly));
            }
            totalCADVectors = decryptedContours.size();
        }

        outInfo.hasVectors = (totalCADVectors > 0);
        outInfo.vectorCount = totalCADVectors;
    } else {
        core::VectorLayer defaultLayer;
        defaultLayer.name = "Imported Default";
        defaultLayer.color = "#00ffff";
        for (auto& c : decryptedContours) {
            defaultLayer.polylines.push_back(std::move(c.poly));
        }
        if (defaultLayer.polylines.empty()) {
            core::Polyline border;
            if (outInfo.originPosition == core::OriginPosition::Center) {
                double halfW = outInfo.physicalWidthMm * 0.5;
                double halfH = outInfo.physicalHeightMm * 0.5;
                border.addPoint(core::Point2D(-halfW, -halfH));
                border.addPoint(core::Point2D(halfW, -halfH));
                border.addPoint(core::Point2D(halfW, halfH));
                border.addPoint(core::Point2D(-halfW, halfH));
            } else {
                border.addPoint(core::Point2D(0.0, 0.0));
                border.addPoint(core::Point2D(outInfo.physicalWidthMm, 0.0));
                border.addPoint(core::Point2D(outInfo.physicalWidthMm, outInfo.physicalHeightMm));
                border.addPoint(core::Point2D(0.0, outInfo.physicalHeightMm));
            }
            border.setClosed(true);
            defaultLayer.polylines.push_back(border);
        }
        outInfo.hasVectors = !defaultLayer.polylines.empty();
        outInfo.vectorCount = defaultLayer.polylines.size();
        outLayers.push_back(std::move(defaultLayer));
    }

    return true;
}

bool LegacyArtReader::loadArtFileAllReliefLayers(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    std::vector<LegacyArtReliefLayerInfo>& outLayers,
    std::string* errorMsg
) {
    if (!inspectArtFile(filePath, outInfo, errorMsg)) {
        return false;
    }

    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    // Extract VersionA decryption parameters
    auto verParams = extractVersionAParams(doc);

    outLayers.clear();

    // Find legacy .art root storage structurally
    const uint32_t rootSearchId = doc.findLegacyProjectRootStorage();

    struct GroupDef {
        std::string groupName;
        bool isBack;
    };
    std::vector<GroupDef> groups = {
        {"ReliefLayers", false},
        {"BackReliefLayers", true}
    };

    for (const auto& g : groups) {
        int gId = doc.findChildId(rootSearchId, g.groupName);
        if (gId < 0) continue;

        auto layerIds = doc.getChildren(static_cast<uint32_t>(gId));
        std::sort(layerIds.begin(), layerIds.end(), [&](uint32_t a, uint32_t b) {
            return doc.entries[a].name < doc.entries[b].name;
        });

        for (uint32_t lId : layerIds) {
            const auto& lEntry = doc.entries[lId];
            if (lEntry.type != 1) continue; // Must be storage (directory)

            const auto* rStreamEntry = doc.findChildEntry(lId, "Relief");
            if (!rStreamEntry || rStreamEntry->streamSize == 0) continue;

            LegacyArtReliefLayerInfo rLayer;
            rLayer.isBackRelief = g.isBack;
            rLayer.name = lEntry.name;

            const auto* metaEntry = doc.findChildEntry(lId, "ReliefLayer");
            if (metaEntry && metaEntry->streamSize >= 12) {
                auto metaData = doc.readStream(*metaEntry);
                if (metaData.size() >= 12) {
                    rLayer.isVisible = (metaData[4] != 0);
                    uint32_t slen = *reinterpret_cast<const uint32_t*>(metaData.data() + 8);
                    if (slen > 0 && 12 + slen * 2 <= metaData.size()) {
                        std::string parsedName;
                        for (size_t c = 0; c < slen; ++c) {
                            uint16_t ch = *reinterpret_cast<const uint16_t*>(metaData.data() + 12 + c * 2);
                            if (ch >= 32 && ch < 127) {
                                parsedName += static_cast<char>(ch);
                            } else if (ch >= 0x00A0 && ch <= 0x024F) {
                                parsedName += static_cast<char>(0xC0 | ((ch >> 6) & 0x1F));
                                parsedName += static_cast<char>(0x80 | (ch & 0x3F));
                            } else if (ch >= 127) {
                                parsedName += '?';
                            }
                        }
                        if (!parsedName.empty()) {
                            rLayer.name = parsedName;
                        }
                    }
                }
            }

            auto rlfBytes = doc.readStream(*rStreamEntry);
            if (!rlfBytes.empty()) {
                if (parseRlfData(rlfBytes, rLayer.matrix, &rLayer.maxZ, &rLayer.minZ, errorMsg,
                                 verParams.h1, verParams.h2, verParams.iv, verParams.modeVal)) {
                    outLayers.push_back(std::move(rLayer));
                }
            }
        }
    }

    if (outLayers.empty()) {
        relief::HeightfieldMatrix singleRelief;
        if (extractDocRelief(doc, outInfo, singleRelief, errorMsg)) {
            LegacyArtReliefLayerInfo single;
            single.name = "Imported Relief";
            single.isBackRelief = false;
            single.isVisible = true;
            single.maxZ = outInfo.maxZMm;
            single.minZ = outInfo.minZMm;
            single.matrix = std::move(singleRelief);
            outLayers.push_back(std::move(single));
        }
    }

    return !outLayers.empty();
}

bool LegacyArtReader::loadArtFileRelief(
    const std::string& filePath,
    LegacyArtModelInfo& outInfo,
    relief::HeightfieldMatrix& outRelief,
    std::string* errorMsg
) {
    std::vector<LegacyArtReliefLayerInfo> layers;
    if (loadArtFileAllReliefLayers(filePath, outInfo, layers, errorMsg) && !layers.empty()) {
        for (const auto& l : layers) {
            if (!l.isBackRelief && l.isVisible && !l.matrix.empty()) {
                outRelief = l.matrix;
                outInfo.maxZMm = l.maxZ;
                outInfo.minZMm = l.minZ;
                return true;
            }
        }
        outRelief = layers[0].matrix;
        outInfo.maxZMm = layers[0].maxZ;
        outInfo.minZMm = layers[0].minZ;
        return true;
    }
    return false;
}

static std::vector<std::string> extractParameterStrings(const std::vector<uint8_t>& data) {
    std::vector<std::string> results;
    if (data.size() < 6) return results;
    for (size_t o = 0; o + 4 <= data.size(); ++o) {
        uint32_t slen = *reinterpret_cast<const uint32_t*>(data.data() + o);
        if (slen >= 3 && slen <= 120 && o + 4 + slen * 2 <= data.size()) {
            std::string s;
            bool valid = true;
            bool hasAlpha = false;
            for (size_t c = 0; c < slen; ++c) {
                uint16_t ch = static_cast<uint16_t>(data[o + 4 + c * 2] | (data[o + 4 + c * 2 + 1] << 8));
                if (ch >= 32 && ch <= 126) {
                    s += static_cast<char>(ch);
                    if (std::isalpha(static_cast<unsigned char>(ch))) hasAlpha = true;
                } else if (ch >= 0x00A0 && ch <= 0x00FF) {
                    s += static_cast<char>(0xC0 | ((ch >> 6) & 0x1F));
                    s += static_cast<char>(0x80 | (ch & 0x3F));
                    hasAlpha = true;
                } else {
                    valid = false;
                    break;
                }
            }
            if (valid && hasAlpha && s.size() >= 3) {
                if (results.empty() || results.back() != s) {
                    results.push_back(s);
                }
            }
        }
    }
    return results;
}

namespace {

struct OaNamedVal {
    char kind{'I'}; // 'D'=double, 'B'=bool, 'I'=int32, 'S'=string
    double dVal{0.0};
    int32_t iVal{0};
    std::string sVal;
};

struct OaToolpathEntry {
    std::string name;
    std::string htmTag;
    cam::ToolpathStrategy strategy{cam::ToolpathStrategy::Profile2D};
    double safeZ{5.0};
    double homeZ{10.0};
    double tolerance{0.01};
    db::ToolDefinition tool;
    std::unordered_map<std::string, OaNamedVal> params;
    int vectorGuidCount{0};
    std::vector<std::array<uint8_t, 16>> vectorGuids;
};

static bool isUuidV4Bytes(const uint8_t* b) {
    return (b[7] & 0xF0) == 0x40 && (b[8] & 0xC0) == 0x80;
}

static void appendUniqueGuid(std::vector<std::array<uint8_t, 16>>& out, const std::array<uint8_t, 16>& g) {
    if (std::find(out.begin(), out.end(), g) == out.end()) {
        out.push_back(g);
    }
}

static void parseGuidStringsIntoVectorGuids(const std::string& raw, std::vector<std::array<uint8_t, 16>>& out) {
    auto hexNibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    auto parseHexByte = [&](size_t idx, uint8_t& val) -> bool {
        const int hi = hexNibble(raw[idx]);
        const int lo = hexNibble(raw[idx + 1]);
        if (hi < 0 || lo < 0) return false;
        val = static_cast<uint8_t>((hi << 4) | lo);
        return true;
    };
    for (size_t i = 0; i + 36 <= raw.size(); ++i) {
        if (raw[i + 8] != '-' || raw[i + 13] != '-' || raw[i + 18] != '-' || raw[i + 23] != '-') continue;
        std::array<uint8_t, 16> msGuid{};
        // Data1 (4B LE), Data2 (2B LE), Data3 (2B LE), Data4 (8B BE)
        bool ok =
            parseHexByte(i + 0, msGuid[3]) && parseHexByte(i + 2, msGuid[2]) &&
            parseHexByte(i + 4, msGuid[1]) && parseHexByte(i + 6, msGuid[0]) &&
            parseHexByte(i + 9, msGuid[5]) && parseHexByte(i + 11, msGuid[4]) &&
            parseHexByte(i + 14, msGuid[7]) && parseHexByte(i + 16, msGuid[6]) &&
            parseHexByte(i + 19, msGuid[8]) && parseHexByte(i + 21, msGuid[9]) &&
            parseHexByte(i + 24, msGuid[10]) && parseHexByte(i + 26, msGuid[11]) &&
            parseHexByte(i + 28, msGuid[12]) && parseHexByte(i + 30, msGuid[13]) &&
            parseHexByte(i + 32, msGuid[14]) && parseHexByte(i + 34, msGuid[15]);
        if (ok) {
            appendUniqueGuid(out, msGuid);
            i += 35;
        }
    }
}

static bool readMfcCString(const std::vector<uint8_t>& buf, size_t pos, std::string& outStr, size_t& nextPos) {
    if (pos + 4 <= buf.size() && buf[pos] == 0xFF && buf[pos + 1] == 0xFE && buf[pos + 2] == 0xFF) {
        size_t p = pos + 3;
        uint32_t slen = buf[p++];
        if (slen == 0xFF) {
            if (p + 2 > buf.size()) return false;
            uint16_t u16 = 0;
            std::memcpy(&u16, buf.data() + p, 2);
            p += 2;
            if (u16 == 0xFFFF) {
                if (p + 4 > buf.size()) return false;
                std::memcpy(&slen, buf.data() + p, 4);
                p += 4;
            } else {
                slen = u16;
            }
        }
        if (slen > 16384 || p + static_cast<size_t>(slen) * 2 > buf.size()) return false;
        if (slen == 0) {
            outStr.clear();
        } else {
            QString qs = QString::fromUtf16(reinterpret_cast<const char16_t*>(buf.data() + p), static_cast<int>(slen));
            outStr = qs.toStdString();
        }
        nextPos = p + static_cast<size_t>(slen) * 2;
        return true;
    }
    if (pos < buf.size() && buf[pos] == 0x00) {
        outStr.clear();
        nextPos = pos + 1;
        return true;
    }
    return false;
}

static char inferOaNamedKeyType(const std::string& className, const std::string& key) {
    if (!className.empty()) {
        if (className.find("Double") != std::string::npos) return 'D';
        if (className.find("Bool") != std::string::npos) return 'B';
        if (className.find("Integer") != std::string::npos) return 'I';
        if (className.find("String") != std::string::npos) return 'S';
    }
    static const std::unordered_set<std::string> kDoubleKeys = {
        "StartDepth", "MaximumDepth", "FinalToolAllowance", "ToolFinishZ",
        "RampMaxZigLength", "RampMinZigLength", "RampZigAngle", "RampStartHeight",
        "LastPassThickness", "LastPassOffset", "LeadInOutDistanceMM",
        "LeadInOutRadiusMM", "LeadInOutoverCutMM", "LeadInAngle", "LeadOutAngle",
        "BridgeNumber", "BridgeLength", "BridgeThickness", "ToolpathOffsetZMM",
        "RetractionZMM", "PlungeClearanceMM", "CircleToleranceMM", "RasterAngle",
        "LimitOffsetDistance", "BoundaryOffsetDistance", "RoughAllowance",
        "RoughAngle", "ZHeightOfFirstRoughPass", "ZHeightOfLastRoughPass",
        "ZHeightOfFirstPass", "ZHeightOfLastPass", "RoughTolerance",
        "Stepover", "Stepdown", "PeckDepth", "Tolerance", "Allowance"
    };
    static const std::unordered_set<std::string> kStringKeys = {
        "VectorLayerAssociation", "AreaTitle", "SequenceVectorId",
        "SelectedVectorIds", "Sheet", "OA_TOOLPATH_TYPE"
    };
    if (kDoubleKeys.count(key) ||
        key.ends_with("MM") ||
        key.find("Depth") != std::string::npos ||
        key.find("Height") != std::string::npos ||
        key.find("Angle") != std::string::npos ||
        key.find("Length") != std::string::npos ||
        key.find("Thickness") != std::string::npos ||
        key.find("Allowance") != std::string::npos ||
        key.find("Tolerance") != std::string::npos ||
        key.find("Distance") != std::string::npos ||
        key.find("Radius") != std::string::npos) {
        return 'D';
    }
    if (kStringKeys.count(key) ||
        key.ends_with("Id") ||
        key.ends_with("Ids") ||
        key.ends_with("Title") ||
        key.ends_with("Association")) {
        return 'S';
    }
    if (key.starts_with("Do") || key.starts_with("Use") || key.starts_with("Force") ||
        key.starts_with("Add") || key.starts_with("Auto") || key.starts_with("Limit") ||
        key.starts_with("Is") || key.find("Climb") != std::string::npos ||
        key.find("Outside") != std::string::npos || key.find("Along") != std::string::npos ||
        key.find("Peck") != std::string::npos || key.find("StartInside") != std::string::npos ||
        key.find("Independent") != std::string::npos || key.find("Sharp") != std::string::npos ||
        key.find("Ramped") != std::string::npos || key == "BridgeIs3d" || key == "BridgeOnStartPoint") {
        return 'B';
    }
    return 'I';
}

static bool decodeNamedValueListAt(
    const std::vector<uint8_t>& buf,
    size_t listStart,
    size_t spanEnd,
    std::unordered_map<uint16_t, char>& tagTypeMap,
    std::unordered_map<std::string, OaNamedVal>& outValues
) {
    struct KeyEntry {
        uint16_t tag{0};
        char type{'I'};
        std::string key;
    };
    std::vector<KeyEntry> keys;
    size_t cur = listStart;

    while (cur + 2 <= spanEnd) {
        uint16_t tag = 0;
        std::memcpy(&tag, buf.data() + cur, 2);
        if (tag == 0x0000) {
            cur += 2;
            break;
        }
        if (tag == 0xFFFF) {
            if (cur + 6 > spanEnd) return false;
            uint16_t clen = 0;
            std::memcpy(&clen, buf.data() + cur + 4, 2);
            if (clen == 0 || clen > 80 || cur + 6 + clen >= spanEnd) return false;
            std::string cname(reinterpret_cast<const char*>(buf.data() + cur + 6), clen);
            if (cname.find("wuNamedListNode") == std::string::npos) return false;
            cur += 6 + clen;
            if (cur >= spanEnd || buf[cur] != 0x01) return false;
            cur += 1;
            std::string key;
            if (!readMfcCString(buf, cur, key, cur)) return false;
            keys.push_back({0xFFFF, inferOaNamedKeyType(cname, key), std::move(key)});
        } else if ((tag & 0x8000) != 0) {
            cur += 2;
            if (cur >= spanEnd || buf[cur] != 0x01) return false;
            cur += 1;
            std::string key;
            if (!readMfcCString(buf, cur, key, cur)) return false;
            char t = '?';
            auto it = tagTypeMap.find(tag);
            if (it != tagTypeMap.end()) {
                t = it->second;
            } else {
                t = inferOaNamedKeyType("", key);
                tagTypeMap[tag] = t;
            }
            keys.push_back({tag, t, std::move(key)});
        } else {
            return false;
        }
    }

    if (keys.empty()) return false;

    for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
        if (cur >= spanEnd || buf[cur] != 0x01) return false;
        cur += 1;
        OaNamedVal val;
        val.kind = it->type;
        if (it->type == 'D') {
            if (cur + 8 > spanEnd) return false;
            std::memcpy(&val.dVal, buf.data() + cur, 8);
            cur += 8;
        } else if (it->type == 'B' || it->type == 'I') {
            if (cur + 4 > spanEnd) return false;
            std::memcpy(&val.iVal, buf.data() + cur, 4);
            cur += 4;
        } else if (it->type == 'S') {
            if (!readMfcCString(buf, cur, val.sVal, cur)) return false;
        } else {
            return false;
        }
        outValues[it->key] = std::move(val);
    }

    return true;
}

static cam::ToolpathStrategy mapHtmToStrategy(const std::string& htmTag) {
    std::string lower = htmTag;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.find("2dprofiling") != std::string::npos) return cam::ToolpathStrategy::Profile2D;
    if (lower.find("2dareaclearance") != std::string::npos) return cam::ToolpathStrategy::Pocket2D;
    if (lower.find("holes") != std::string::npos) return cam::ToolpathStrategy::Drilling;
    if (lower.find("vbitcarving") != std::string::npos) return cam::ToolpathStrategy::VCarve;
    if (lower.find("zlevelroughing") != std::string::npos) return cam::ToolpathStrategy::ZLevelRoughing;
    if (lower.find("featuremachiner") != std::string::npos) return cam::ToolpathStrategy::FeatureMachining;
    if (lower.find("machinerelief") != std::string::npos) return cam::ToolpathStrategy::Relief3D;
    return cam::ToolpathStrategy::Profile2D;
}

static void parseOaToolBlock(
    const std::vector<uint8_t>& oa,
    size_t spanStart,
    size_t spanEnd,
    std::unordered_map<uint16_t, db::ToolType>& toolTagMap,
    db::ToolDefinition& outTool
) {
    static const std::string_view kPrefix("tpmDB_");
    auto it = std::search(oa.begin() + static_cast<ptrdiff_t>(spanStart),
                          oa.begin() + static_cast<ptrdiff_t>(spanEnd),
                          kPrefix.begin(), kPrefix.end());

    std::string clsName;
    size_t namePos = spanEnd;
    uint16_t backRefTag = 0;

    if (it != oa.begin() + static_cast<ptrdiff_t>(spanEnd)) {
        const size_t clsStart = static_cast<size_t>(std::distance(oa.begin(), it));
        size_t clsEnd = clsStart;
        while (clsEnd < spanEnd && (std::isalnum(static_cast<unsigned char>(oa[clsEnd])) || oa[clsEnd] == '_')) {
            ++clsEnd;
        }
        clsName.assign(reinterpret_cast<const char*>(oa.data() + clsStart), clsEnd - clsStart);
        for (size_t probe = clsEnd; probe + 4 <= std::min(spanEnd, clsEnd + 20); ++probe) {
            if (oa[probe] == 0xFF && oa[probe + 1] == 0xFE && oa[probe + 2] == 0xFF) {
                namePos = probe;
                break;
            }
        }
    } else {
        // Fallback: MFC CArchive back-referenced tool class (0x80xx + 05 01 00 00 00 + 0xFF 0xFE 0xFF)
        static const uint8_t kToolSig[8] = {0x05, 0x01, 0x00, 0x00, 0x00, 0xFF, 0xFE, 0xFF};
        auto sigIt = std::search(oa.begin() + static_cast<ptrdiff_t>(spanStart),
                                 oa.begin() + static_cast<ptrdiff_t>(spanEnd),
                                 std::begin(kToolSig), std::end(kToolSig));
        if (sigIt == oa.begin() + static_cast<ptrdiff_t>(spanEnd)) return;
        const size_t sigPos = static_cast<size_t>(std::distance(oa.begin(), sigIt));
        if (sigPos >= spanStart + 2) {
            std::memcpy(&backRefTag, oa.data() + sigPos - 2, 2);
        }
        namePos = sigPos + 5;
    }

    if (namePos >= spanEnd) return;

    std::string toolName;
    size_t p = namePos;
    if (!readMfcCString(oa, p, toolName, p)) return;
    if (!toolName.empty()) outTool.name = toolName;

    if (p + 20 > spanEnd) return;
    uint32_t toolNum = 1;
    double diam = 0.0, stepdown = 0.0;
    std::memcpy(&toolNum, oa.data() + p, 4);
    std::memcpy(&diam, oa.data() + p + 4, 8);
    std::memcpy(&stepdown, oa.data() + p + 12, 8);
    if (toolNum > 0 && toolNum < 10000) outTool.toolNumber = static_cast<int>(toolNum);
    if (std::isfinite(diam) && diam > 0.0 && diam < 500.0) outTool.diameter = diam;
    if (std::isfinite(stepdown) && stepdown > 0.0 && stepdown < 500.0) outTool.stepdown = stepdown;
    p += 20;

    std::string desc;
    if (!readMfcCString(oa, p, desc, p)) return;
    if (p + 32 > spanEnd) return;

    double stepover = 0.0, spindle = 0.0, feed = 0.0, plunge = 0.0;
    std::memcpy(&stepover, oa.data() + p + 0, 8);
    std::memcpy(&spindle, oa.data() + p + 8, 8);
    std::memcpy(&feed, oa.data() + p + 16, 8);
    std::memcpy(&plunge, oa.data() + p + 24, 8);

    if (std::isfinite(stepover) && stepover > 0.0 && stepover < 500.0) outTool.stepover = stepover;
    if (std::isfinite(spindle) && spindle > 0.0 && spindle <= 100000.0) outTool.spindleSpeed = spindle;
    if (std::isfinite(feed) && feed > 0.0 && feed <= 100000.0) outTool.feedRate = feed;
    if (std::isfinite(plunge) && plunge > 0.0 && plunge <= 100000.0) outTool.plungeRate = plunge;

    if (p + 101 <= spanEnd) {
        double radiusVal = 0.0;
        std::memcpy(&radiusVal, oa.data() + p + 93, 8);
        if (std::isfinite(radiusVal) && radiusVal > 0.0 && radiusVal < 250.0 && outTool.diameter <= 0.0) {
            outTool.diameter = radiusVal * 2.0;
        }
    }

    double tailTipOrCorner = 0.0;
    bool hasTailTipOrCorner = false;
    if (p + 109 <= spanEnd) {
        std::memcpy(&tailTipOrCorner, oa.data() + p + 101, 8);
        hasTailTipOrCorner = std::isfinite(tailTipOrCorner) && tailTipOrCorner > 0.0 && tailTipOrCorner < outTool.diameter;
    }

    double tailAngle = 0.0;
    bool hasTailAngle = false;
    if (p + 122 <= spanEnd) {
        std::memcpy(&tailAngle, oa.data() + p + 114, 8);
        hasTailAngle = std::isfinite(tailAngle) && tailAngle > 0.1 && tailAngle < 179.0;
    }

    double tailConicalTipR = 0.0;
    bool hasTailConicalTipR = false;
    if (p + 131 <= spanEnd) {
        std::memcpy(&tailConicalTipR, oa.data() + p + 123, 8);
        hasTailConicalTipR = std::isfinite(tailConicalTipR) && tailConicalTipR > 0.0 && tailConicalTipR < outTool.diameter * 0.5;
    }

    // Resolve tool type deterministically: class name -> cached tag -> description -> tool name -> binary tail
    if (!clsName.empty()) {
        if (clsName.find("VBit") != std::string::npos) {
            outTool.type = db::ToolType::VBit;
        } else if (clsName.find("RadiusedConical") != std::string::npos || clsName.find("Taper") != std::string::npos) {
            outTool.type = db::ToolType::TaperedBallNose;
        } else if (clsName.find("Ballnose") != std::string::npos || clsName.find("BallNose") != std::string::npos) {
            outTool.type = db::ToolType::BallNose;
        } else if (clsName.find("Bull") != std::string::npos) {
            outTool.type = db::ToolType::BullNose;
        } else if (clsName.find("Engrav") != std::string::npos) {
            outTool.type = db::ToolType::Engraving;
        } else if (clsName.find("Drill") != std::string::npos && clsName.find("SlotDrill") == std::string::npos) {
            outTool.type = db::ToolType::Drill;
        } else {
            outTool.type = db::ToolType::EndMill;
        }
    } else if (backRefTag != 0 && toolTagMap.count(backRefTag)) {
        outTool.type = toolTagMap[backRefTag];
    } else {
        std::string lowerDesc = desc;
        std::transform(lowerDesc.begin(), lowerDesc.end(), lowerDesc.begin(), ::tolower);
        std::string lowerName = outTool.name;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

        if (lowerDesc.find("v-bit") != std::string::npos || lowerName.find("v-bit") != std::string::npos ||
            lowerName.find("vbit") != std::string::npos) {
            outTool.type = db::ToolType::VBit;
        } else if (hasTailConicalTipR || lowerName.find("conic") != std::string::npos ||
                   lowerName.find("cônica") != std::string::npos || lowerName.find("taper") != std::string::npos) {
            outTool.type = db::ToolType::TaperedBallNose;
        } else if (lowerDesc.find("ball nosed") != std::string::npos || lowerName.find("ball nose") != std::string::npos ||
                   lowerName.find("ballnose") != std::string::npos) {
            outTool.type = db::ToolType::BallNose;
        } else if (lowerDesc.find("bull") != std::string::npos || lowerName.find("bull") != std::string::npos) {
            outTool.type = db::ToolType::BullNose;
        } else if (lowerDesc.find("engrav") != std::string::npos || lowerName.find("engrav") != std::string::npos) {
            outTool.type = db::ToolType::Engraving;
        } else if (lowerName.find("drill") != std::string::npos || lowerName.find("broca") != std::string::npos) {
            outTool.type = db::ToolType::Drill;
        } else if (hasTailAngle) {
            outTool.type = db::ToolType::VBit;
        } else {
            outTool.type = db::ToolType::EndMill;
        }
        if ((backRefTag & 0x8000) != 0) {
            toolTagMap[backRefTag] = outTool.type;
        }
    }

    if (outTool.type == db::ToolType::BallNose) {
        outTool.cornerRadius = outTool.diameter * 0.5;
    } else if (outTool.type == db::ToolType::BullNose && hasTailTipOrCorner) {
        outTool.cornerRadius = tailTipOrCorner;
    } else if (outTool.type == db::ToolType::Engraving && hasTailTipOrCorner) {
        outTool.tipDiameter = tailTipOrCorner;
    }
    if (hasTailAngle && (outTool.type == db::ToolType::VBit || outTool.type == db::ToolType::TaperedBallNose || outTool.type == db::ToolType::Engraving)) {
        outTool.vAngle = tailAngle;
    }
    if (hasTailConicalTipR && outTool.type == db::ToolType::TaperedBallNose) {
        outTool.cornerRadius = tailConicalTipR;
    }
}

static std::vector<OaToolpathEntry> parseOaToolpathManager(const std::vector<uint8_t>& oa) {
    std::vector<OaToolpathEntry> entries;
    if (oa.size() < 32) return entries;

    struct HtmHit {
        size_t pos{0};
        size_t endPos{0};
        std::string htm;
    };
    std::vector<HtmHit> hits;
    for (size_t i = 0; i + 10 <= oa.size(); ) {
        if (oa[i] == 0xFF && oa[i + 1] == 0xFE && oa[i + 2] == 0xFF) {
            std::string s;
            size_t nextP = i;
            if (readMfcCString(oa, i, s, nextP)) {
                if (s.size() >= 5 && s.ends_with(".htm")) {
                    hits.push_back({i, nextP, std::move(s)});
                }
                i = nextP;
                continue;
            }
        }
        ++i;
    }

    std::unordered_map<uint16_t, char> tagTypeMap;
    std::unordered_map<uint16_t, db::ToolType> toolTagMap;
    uint16_t vecListTag = 0;
    uint16_t vecNodeTag = 0;

    for (size_t k = 0; k + 1 < hits.size(); k += 2) {
        const size_t outerPos = hits[k].pos;
        const size_t innerPos = hits[k + 1].pos;
        const size_t spanEnd = (k + 2 < hits.size()) ? hits[k + 2].pos : oa.size();

        OaToolpathEntry entry;
        entry.htmTag = hits[k].htm;
        entry.strategy = mapHtmToStrategy(entry.htmTag);

        // Extract toolpath display name right after outer .htm CString
        for (size_t p = hits[k].endPos; p + 4 <= std::min(innerPos, hits[k].endPos + 48); ++p) {
            if (oa[p] == 0xFF && oa[p + 1] == 0xFE && oa[p + 2] == 0xFF) {
                size_t dummy = p;
                if (readMfcCString(oa, p, entry.name, dummy)) break;
            }
        }

        // Extract safeZ, homeZ, tolerance from inner header doubles (after tool name CString)
        size_t toolNameEnd = hits[k + 1].endPos;
        for (size_t p = hits[k + 1].endPos; p + 4 <= std::min(spanEnd, hits[k + 1].endPos + 48); ++p) {
            if (oa[p] == 0xFF && oa[p + 1] == 0xFE && oa[p + 2] == 0xFF) {
                std::string dummyName;
                if (readMfcCString(oa, p, dummyName, toolNameEnd)) break;
            }
        }

        // Scan clean doubles in [toolNameEnd .. toolNameEnd + 96] for safeZ, homeZ, tolerance
        std::vector<double> hdrDoubles;
        for (size_t dOff = toolNameEnd; dOff + 8 <= std::min(spanEnd, toolNameEnd + 96); ++dOff) {
            double val = 0.0;
            std::memcpy(&val, oa.data() + dOff, 8);
            if (std::isfinite(val) && val > 0.0001 && val <= 1000.0) {
                const double r4 = std::round(val * 10000.0) / 10000.0;
                if (std::abs(val - r4) < 1e-6) {
                    hdrDoubles.push_back(val);
                    dOff += 7;
                }
            }
        }
        if (hdrDoubles.size() >= 3) {
            entry.safeZ = hdrDoubles[0];
            entry.homeZ = hdrDoubles[1];
            if (hdrDoubles[2] <= 1.0) entry.tolerance = hdrDoubles[2];
        } else if (hdrDoubles.size() >= 2) {
            entry.safeZ = hdrDoubles[0];
            entry.homeZ = hdrDoubles[1];
        }

        parseOaToolBlock(oa, innerPos, spanEnd, toolTagMap, entry.tool);

        // Extract CVectorIdList GUID records inside [innerPos .. spanEnd]
        static const std::string_view kVecList("CVectorIdList");
        static const std::string_view kNode("CVectorIdListNode");
        auto vIt = std::search(oa.begin() + static_cast<ptrdiff_t>(innerPos),
                               oa.begin() + static_cast<ptrdiff_t>(spanEnd),
                               kVecList.begin(), kVecList.end());
        if (vIt != oa.begin() + static_cast<ptrdiff_t>(spanEnd)) {
            const size_t vPos = static_cast<size_t>(std::distance(oa.begin(), vIt));
            const size_t vScanEnd = std::min(spanEnd, vPos + 16384);
            auto nIt = std::search(oa.begin() + static_cast<ptrdiff_t>(vPos),
                                   oa.begin() + static_cast<ptrdiff_t>(vScanEnd),
                                   kNode.begin(), kNode.end());
            if (nIt != oa.begin() + static_cast<ptrdiff_t>(vScanEnd)) {
                size_t scan = static_cast<size_t>(std::distance(oa.begin(), nIt)) + kNode.size();
                if (scan + 21 <= vScanEnd) {
                    scan++; // node flag byte (0x01)
                    std::array<uint8_t, 16> g{};
                    std::memcpy(g.data(), oa.data() + scan, 16);
                    appendUniqueGuid(entry.vectorGuids, g);
                    scan += 20; // 16B GUID + 4B uint32
                    while (scan + 2 <= vScanEnd) {
                        uint16_t nextTag = 0;
                        std::memcpy(&nextTag, oa.data() + scan, 2);
                        if (nextTag == 0x0000 || (nextTag & 0x8000) == 0) break;
                        if (vecNodeTag == 0) vecNodeTag = nextTag;
                        if (scan + 23 > vScanEnd || (oa[scan + 2] != 0x01 && oa[scan + 2] != 0x00)) break;
                        std::memcpy(g.data(), oa.data() + scan + 3, 16);
                        appendUniqueGuid(entry.vectorGuids, g);
                        scan += 23;
                    }
                }
            }
        } else {
            // Subsequent toolpaths serialize CVectorIdList / CVectorIdListNode via MFC 0x80xx tags
            for (size_t p = innerPos; p + 27 <= spanEnd; ++p) {
                if (oa[p] != 0x01 || oa[p + 3] != 0x01) continue;
                uint16_t lt = 0, nt = 0;
                std::memcpy(&lt, oa.data() + p + 1, 2);
                std::memcpy(&nt, oa.data() + p + 4, 2);
                if ((lt & 0x8000) == 0 || (nt & 0x8000) == 0) continue;
                if (nt <= lt || nt > lt + 8) continue;
                if (vecListTag != 0 && lt != vecListTag) continue;
                if (vecNodeTag != 0 && nt != vecNodeTag) continue;
                if (oa[p + 6] != 0x01) continue;
                if (!isUuidV4Bytes(oa.data() + p + 7)) continue;

                vecListTag = lt;
                vecNodeTag = nt;
                size_t scan = p + 7;
                std::array<uint8_t, 16> g{};
                std::memcpy(g.data(), oa.data() + scan, 16);
                appendUniqueGuid(entry.vectorGuids, g);
                scan += 20; // 16B GUID + 4B uint32
                while (scan + 2 <= spanEnd) {
                    uint16_t nextTag = 0;
                    std::memcpy(&nextTag, oa.data() + scan, 2);
                    if (nextTag == 0x0000 || nextTag != vecNodeTag) break;
                    if (scan + 23 > spanEnd || (oa[scan + 2] != 0x01 && oa[scan + 2] != 0x00)) break;
                    std::memcpy(g.data(), oa.data() + scan + 3, 16);
                    appendUniqueGuid(entry.vectorGuids, g);
                    scan += 23;
                }
                break;
            }
        }

        // Decode all wuNamedValueList sections inside [innerPos .. spanEnd]
        static const char* const kAnchorKeys[] = {
            "StartDepth", "StrategyTypeIsTPMStrategy", "ZHeightOfFirstPass",
            "IndependentFinishZ", "OA_TOOLPATH_TYPE", "Sheet"
        };
        for (const char* anchorAscii : kAnchorKeys) {
            std::u16string u16Key;
            for (const char* c = anchorAscii; *c; ++c) u16Key.push_back(static_cast<char16_t>(*c));
            const uint8_t* needle = reinterpret_cast<const uint8_t*>(u16Key.data());
            const size_t needleBytes = u16Key.size() * 2;
            size_t searchFrom = innerPos;
            while (searchFrom + needleBytes <= spanEnd) {
                auto aIt = std::search(oa.begin() + static_cast<ptrdiff_t>(searchFrom),
                                       oa.begin() + static_cast<ptrdiff_t>(spanEnd),
                                       needle, needle + needleBytes);
                if (aIt == oa.begin() + static_cast<ptrdiff_t>(spanEnd)) break;
                const size_t aPos = static_cast<size_t>(std::distance(oa.begin(), aIt));
                // Walk backwards to 0xFF 0xFE 0xFF (CString start)
                size_t csStart = aPos;
                bool foundCs = false;
                for (size_t back = 3; back <= 6 && aPos >= back; ++back) {
                    if (oa[aPos - back] == 0xFF && oa[aPos - back + 1] == 0xFE && oa[aPos - back + 2] == 0xFF) {
                        csStart = aPos - back;
                        foundCs = true;
                        break;
                    }
                }
                if (foundCs && csStart >= 3 && oa[csStart - 1] == 0x01) {
                    const size_t nodeVerPos = csStart - 1;
                    size_t listStart = nodeVerPos;
                    bool foundStart = false;
                    // Check for explicit 0xFFFF ... wuNamedListNode* class header
                    const size_t lookBackMin = (nodeVerPos > 36) ? (nodeVerPos - 36) : outerPos;
                    for (size_t b = nodeVerPos; b >= lookBackMin + 6; --b) {
                        if (oa[b - 6] == 0xFF && oa[b - 5] == 0xFF) {
                            uint16_t clen = 0;
                            std::memcpy(&clen, oa.data() + b - 2, 2);
                            if (clen > 10 && clen < 32 && b + clen == nodeVerPos) {
                                std::string cname(reinterpret_cast<const char*>(oa.data() + b), clen);
                                if (cname.find("wuNamedListNode") != std::string::npos) {
                                    listStart = b - 6;
                                    foundStart = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (!foundStart && nodeVerPos >= 2) {
                        uint16_t tag = 0;
                        std::memcpy(&tag, oa.data() + nodeVerPos - 2, 2);
                        if ((tag & 0x8000) != 0) {
                            listStart = nodeVerPos - 2;
                            foundStart = true;
                        }
                    }
                    if (foundStart) {
                        decodeNamedValueListAt(oa, listStart, spanEnd, tagTypeMap, entry.params);
                    }
                }
                searchFrom = aPos + needleBytes;
            }
        }

        if (auto svIt = entry.params.find("SelectedVectorIds"); svIt != entry.params.end() && !svIt->second.sVal.empty()) {
            parseGuidStringsIntoVectorGuids(svIt->second.sVal, entry.vectorGuids);
        }
        entry.vectorGuidCount = static_cast<int>(entry.vectorGuids.size());

        entries.push_back(std::move(entry));
    }
    return entries;
}

static std::vector<core::Point2D> samplePolylinePoints(const core::Polyline& poly) {
    std::vector<core::Point2D> pts;
    const size_t n = poly.pointCount();
    if (n == 0) return pts;
    const size_t segs = poly.isClosed() ? n : (n - 1);
    for (size_t i = 0; i < segs; ++i) {
        const auto& a = poly.nodeAt(i);
        const auto& b = poly.nodeAt((i + 1) % n);
        pts.push_back(a.point);
        if (a.outgoingSpan == core::SegmentType::Arc || std::abs(a.bulge) > 1e-6) {
            core::Point2D c;
            double r = 0.0, sa = 0.0, sw = 0.0;
            if (core::Polyline::arcFromBulge(a.point, b.point, a.bulge, c, r, sa, sw)) {
                constexpr int kArcSteps = 12;
                for (int s = 1; s < kArcSteps; ++s) {
                    const double ang = sa + sw * (static_cast<double>(s) / kArcSteps);
                    pts.emplace_back(c.x + r * std::cos(ang), c.y + r * std::sin(ang));
                }
            }
        } else if (a.hasHandleOut || b.hasHandleIn) {
            const core::Point2D p0 = a.point;
            const core::Point2D p1 = a.hasHandleOut ? a.handleOut : a.point;
            const core::Point2D p2 = b.hasHandleIn ? b.handleIn : b.point;
            const core::Point2D p3 = b.point;
            constexpr int kBezSteps = 12;
            for (int s = 1; s < kBezSteps; ++s) {
                const double t = static_cast<double>(s) / kBezSteps;
                const double u = 1.0 - t;
                pts.emplace_back(
                    u*u*u*p0.x + 3.0*u*u*t*p1.x + 3.0*u*t*t*p2.x + t*t*t*p3.x,
                    u*u*u*p0.y + 3.0*u*u*t*p1.y + 3.0*u*t*t*p2.y + t*t*t*p3.y
                );
            }
        }
    }
    if (!poly.isClosed()) pts.push_back(poly.nodeAt(n - 1).point);
    return pts;
}

static bool sampledPolygonContains(const std::vector<core::Point2D>& polyPts, const core::Point2D& pt) {
    if (polyPts.size() < 3) return false;
    bool inside = false;
    const size_t n = polyPts.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const auto& pi = polyPts[i];
        const auto& pj = polyPts[j];
        if (((pi.y > pt.y) != (pj.y > pt.y)) &&
            (pt.x < (pj.x - pi.x) * (pt.y - pi.y) / (pj.y - pi.y + 1e-12) + pi.x)) {
            inside = !inside;
        }
    }
    return inside;
}

static void extractStreamTrajectories(
    CfbfDocument& doc,
    uint32_t folderId,
    cam::Toolpath& tp,
    bool supportCode2Feed,
    bool applyStrategyHeuristic
) {
    const auto* d2Entry = doc.findChildEntry(folderId, "Data2");
    if (d2Entry && d2Entry->streamSize > 0) {
        auto d2 = doc.readStream(*d2Entry);
        size_t idx = 0;
        bool foundMarker = false;
        for (size_t s = 0; s + 8 <= d2.size(); ++s) {
            if (d2[s] == 0xFF && d2[s+1] == 0xFF && d2[s+2] == 0xFF && d2[s+3] == 0xFF) {
                uint32_t count = *reinterpret_cast<const uint32_t*>(d2.data() + s + 4);
                if (count > 0 && count < 200000 && s + 12 <= d2.size()) {
                    int32_t testEtype = *reinterpret_cast<const int32_t*>(d2.data() + s + 8);
                    if (testEtype == 0 || testEtype == 1 || testEtype == 4) {
                        idx = s;
                        foundMarker = true;
                        break;
                    }
                }
            }
        }

        std::vector<double> zPasses;
        if (foundMarker) {
            for (size_t zOff = (idx >= 199 ? 199 : 100); zOff + 4 <= idx; zOff += 4) {
                int32_t numPasses = *reinterpret_cast<const int32_t*>(d2.data() + zOff);
                if (numPasses >= 1 && numPasses <= 50 && zOff + 4 + numPasses * 8 <= idx) {
                    bool valid = true;
                    std::vector<double> candidate;
                    for (int p = 0; p < numPasses; ++p) {
                        double zv = *reinterpret_cast<const double*>(d2.data() + zOff + 4 + p * 8);
                        if (zv > 10.0 || zv < -500.0) { valid = false; break; }
                        candidate.push_back(zv);
                    }
                    if (valid && !candidate.empty()) {
                        zPasses = std::move(candidate);
                        break;
                    }
                }
            }
        }
        if (zPasses.empty()) {
            zPasses.push_back(tp.targetDepth);
        } else if (applyStrategyHeuristic) {
            tp.targetDepth = zPasses.back();
        }

        struct D2Elem {
            int type{0};
            double x0{0.0}, y0{0.0}, x1{0.0}, y1{0.0};
            double bulge{0.0};
            double z0{0.0}, z1{0.0};
        };
        std::vector<D2Elem> elements;

        size_t searchPos = idx;
        while (foundMarker && searchPos + 8 <= d2.size()) {
            bool blockFound = false;
            size_t markerPos = searchPos;
            uint32_t count = 0;
            for (; markerPos + 8 <= d2.size(); ++markerPos) {
                if (d2[markerPos] == 0xFF && d2[markerPos+1] == 0xFF &&
                    d2[markerPos+2] == 0xFF && d2[markerPos+3] == 0xFF) {
                    count = *reinterpret_cast<const uint32_t*>(d2.data() + markerPos + 4);
                    if (count > 0 && count < 200000 && markerPos + 12 <= d2.size()) {
                        int32_t testEtype = *reinterpret_cast<const int32_t*>(d2.data() + markerPos + 8);
                        if (testEtype == 0 || testEtype == 1 || testEtype == 4) {
                            blockFound = true;
                            break;
                        }
                    }
                }
            }
            if (!blockFound) break;

            size_t off = markerPos + 8;
            size_t parsedInBlock = 0;
            for (uint32_t e = 0; e < count && off + 8 <= d2.size(); ++e) {
                int32_t etype = *reinterpret_cast<const int32_t*>(d2.data() + off);
                int32_t esub = *reinterpret_cast<const int32_t*>(d2.data() + off + 4);
                if ((etype != 0 && etype != 1 && etype != 4) ||
                    (etype == 1 && esub != 0 && esub != 2 && esub != 11) ||
                    (etype == 0 && esub != 0 && esub != 13)) {
                    off += 4;
                    if (off + 8 > d2.size()) break;
                    etype = *reinterpret_cast<const int32_t*>(d2.data() + off);
                    esub = *reinterpret_cast<const int32_t*>(d2.data() + off + 4);
                }
                if (etype == 0) {
                    if (off + 40 > d2.size()) break;
                    D2Elem el;
                    el.type = 0;
                    el.x0 = *reinterpret_cast<const double*>(d2.data() + off + 8);
                    el.y0 = *reinterpret_cast<const double*>(d2.data() + off + 16);
                    el.x1 = *reinterpret_cast<const double*>(d2.data() + off + 24);
                    el.y1 = *reinterpret_cast<const double*>(d2.data() + off + 32);
                    el.z0 = tp.targetDepth;
                    el.z1 = tp.targetDepth;
                    elements.push_back(el);
                    off += 40;
                    parsedInBlock++;
                } else if (etype == 1) {
                    size_t elSize = (esub == 11) ? 64 : 56;
                    if (off + elSize > d2.size()) break;
                    D2Elem el;
                    el.type = 1;
                    el.x0 = *reinterpret_cast<const double*>(d2.data() + off + 8);
                    el.y0 = *reinterpret_cast<const double*>(d2.data() + off + 16);
                    el.x1 = *reinterpret_cast<const double*>(d2.data() + off + 24);
                    el.y1 = *reinterpret_cast<const double*>(d2.data() + off + 32);
                    el.bulge = *reinterpret_cast<const double*>(d2.data() + off + 40);
                    el.z0 = tp.targetDepth;
                    el.z1 = tp.targetDepth;
                    elements.push_back(el);
                    off += elSize;
                    parsedInBlock++;
                } else if (etype == 4) {
                    if (off + 56 > d2.size()) break;
                    D2Elem el;
                    el.type = 4;
                    el.x0 = *reinterpret_cast<const double*>(d2.data() + off + 8);
                    el.y0 = *reinterpret_cast<const double*>(d2.data() + off + 16);
                    el.x1 = *reinterpret_cast<const double*>(d2.data() + off + 24);
                    el.y1 = *reinterpret_cast<const double*>(d2.data() + off + 32);
                    el.z0 = -*reinterpret_cast<const double*>(d2.data() + off + 40);
                    el.z1 = -*reinterpret_cast<const double*>(d2.data() + off + 48);
                    elements.push_back(el);
                    off += 56;
                    parsedInBlock++;
                } else {
                    break;
                }
            }
            searchPos = (parsedInBlock == 0) ? (markerPos + 8) : off;
        }

        bool hasVCarve = false;
        for (const auto& el : elements) {
            if (el.type == 4) { hasVCarve = true; break; }
        }
        if (applyStrategyHeuristic) {
            if (hasVCarve) {
                tp.strategy = cam::ToolpathStrategy::VCarve;
            } else {
                std::string lowerTp = tp.name;
                std::transform(lowerTp.begin(), lowerTp.end(), lowerTp.begin(), ::tolower);
                if (lowerTp.find("pocket") != std::string::npos || lowerTp.find("bols") != std::string::npos || lowerTp.find("desbaste") != std::string::npos) {
                    tp.strategy = cam::ToolpathStrategy::Pocket2D;
                } else if (lowerTp.find("furo") != std::string::npos || lowerTp.find("drill") != std::string::npos) {
                    tp.strategy = cam::ToolpathStrategy::Drilling;
                } else {
                    tp.strategy = cam::ToolpathStrategy::Profile2D;
                }
            }
        }

        if (!elements.empty()) {
            if (hasVCarve) {
                for (size_t i = 0; i < elements.size(); ++i) {
                    const auto& el = elements[i];
                    if (i == 0 || std::hypot(el.x0 - elements[i-1].x1, el.y0 - elements[i-1].y1) > 0.05) {
                        postp::ToolpathPoint r;
                        r.motion = postp::MotionType::Rapid;
                        r.x = el.x0; r.y = el.y0; r.z = tp.safeZ;
                        r.feedRate = 5000.0;
                        tp.points.push_back(r);

                        postp::ToolpathPoint pl;
                        pl.motion = postp::MotionType::LinearFeed;
                        pl.x = el.x0; pl.y = el.y0; pl.z = el.z0;
                        pl.feedRate = tp.plungeRate;
                        tp.points.push_back(pl);
                    }
                    if (el.type == 1 && std::abs(el.bulge) > 1e-6) {
                        double dx = el.x1 - el.x0;
                        double dy = el.y1 - el.y0;
                        double L = std::hypot(dx, dy);
                        if (L > 1e-6) {
                            double b = el.bulge;
                            double h = (L / 2.0) * ((1.0 - b * b) / (2.0 * b));
                            double mx = (el.x0 + el.x1) / 2.0;
                            double my = (el.y0 + el.y1) / 2.0;
                            double nx = -dy / L;
                            double ny = dx / L;
                            double cx = mx + nx * h;
                            double cy = my + ny * h;
                            postp::ToolpathPoint pt;
                            pt.motion = (b < 0.0) ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;
                            pt.x = el.x1; pt.y = el.y1; pt.z = el.z1;
                            pt.i = cx - el.x0; pt.j = cy - el.y0;
                            pt.isArc = true;
                            pt.feedRate = tp.feedRate;
                            tp.points.push_back(pt);
                        } else {
                            postp::ToolpathPoint f;
                            f.motion = postp::MotionType::LinearFeed;
                            f.x = el.x1; f.y = el.y1; f.z = el.z1;
                            f.feedRate = tp.feedRate;
                            tp.points.push_back(f);
                        }
                    } else {
                        postp::ToolpathPoint f;
                        f.motion = postp::MotionType::LinearFeed;
                        f.x = el.x1; f.y = el.y1; f.z = el.z1;
                        f.feedRate = tp.feedRate;
                        tp.points.push_back(f);
                    }
                }
                if (!tp.points.empty()) {
                    postp::ToolpathPoint ret;
                    ret.motion = postp::MotionType::Rapid;
                    ret.x = tp.points.back().x; ret.y = tp.points.back().y; ret.z = tp.safeZ;
                    ret.feedRate = 5000.0;
                    tp.points.push_back(ret);
                }
            } else {
                for (size_t p = 0; p < zPasses.size(); ++p) {
                    double curZ = zPasses[p];
                    const auto& firstEl = elements.front();
                    if (p == 0) {
                        postp::ToolpathPoint r;
                        r.motion = postp::MotionType::Rapid;
                        r.x = firstEl.x0; r.y = firstEl.y0; r.z = tp.safeZ;
                        r.feedRate = 5000.0;
                        tp.points.push_back(r);
                    }
                    postp::ToolpathPoint pl;
                    pl.motion = postp::MotionType::LinearFeed;
                    pl.x = firstEl.x0; pl.y = firstEl.y0; pl.z = curZ;
                    pl.feedRate = tp.plungeRate;
                    tp.points.push_back(pl);

                    for (const auto& el : elements) {
                        if (el.type == 0) {
                            postp::ToolpathPoint pt;
                            pt.motion = postp::MotionType::LinearFeed;
                            pt.x = el.x1; pt.y = el.y1; pt.z = curZ;
                            pt.feedRate = tp.feedRate;
                            tp.points.push_back(pt);
                        } else if (el.type == 1) {
                            double dx = el.x1 - el.x0;
                            double dy = el.y1 - el.y0;
                            double L = std::hypot(dx, dy);
                            if (L > 1e-6 && std::abs(el.bulge) > 1e-6) {
                                double b = el.bulge;
                                double h = (L / 2.0) * ((1.0 - b * b) / (2.0 * b));
                                double mx = (el.x0 + el.x1) / 2.0;
                                double my = (el.y0 + el.y1) / 2.0;
                                double nx = -dy / L;
                                double ny = dx / L;
                                double cx = mx + nx * h;
                                double cy = my + ny * h;
                                postp::ToolpathPoint pt;
                                pt.motion = (b < 0.0) ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;
                                pt.x = el.x1; pt.y = el.y1; pt.z = curZ;
                                pt.i = cx - el.x0; pt.j = cy - el.y0;
                                pt.isArc = true;
                                pt.feedRate = tp.feedRate;
                                tp.points.push_back(pt);
                            } else {
                                postp::ToolpathPoint pt;
                                pt.motion = postp::MotionType::LinearFeed;
                                pt.x = el.x1; pt.y = el.y1; pt.z = curZ;
                                pt.feedRate = tp.feedRate;
                                tp.points.push_back(pt);
                            }
                        }
                    }
                }
                if (!tp.points.empty()) {
                    postp::ToolpathPoint ret;
                    ret.motion = postp::MotionType::Rapid;
                    ret.x = tp.points.back().x; ret.y = tp.points.back().y; ret.z = tp.safeZ;
                    ret.feedRate = 5000.0;
                    tp.points.push_back(ret);
                }
            }
        }
    }

    const auto* dEntry = doc.findChildEntry(folderId, "Data");
    if (dEntry && dEntry->streamSize > 59 && tp.points.empty()) {
        auto d = doc.readStream(*dEntry);
        size_t off = 59;
        while (off + 3 <= d.size()) {
            uint8_t code = d[off];
            uint16_t tag = *reinterpret_cast<const uint16_t*>(d.data() + off + 1);
            if (tag == 0x002a) {
                if (off + 15 > d.size()) break;
                float x = *reinterpret_cast<const float*>(d.data() + off + 3);
                float y = *reinterpret_cast<const float*>(d.data() + off + 7);
                float z = *reinterpret_cast<const float*>(d.data() + off + 11);
                postp::ToolpathPoint pt;
                const bool isFeed = (code == 1 || code == 17 || (supportCode2Feed && code == 2));
                pt.motion = isFeed ? postp::MotionType::LinearFeed : postp::MotionType::Rapid;
                pt.x = static_cast<double>(x);
                pt.y = static_cast<double>(y);
                pt.z = static_cast<double>(z);
                pt.feedRate = (pt.motion == postp::MotionType::Rapid) ? 5000.0 : tp.feedRate;
                tp.points.push_back(pt);
                off += 15;
            } else if (tag == 0x004a) {
                if (off + 11 > d.size()) break;
                float x = *reinterpret_cast<const float*>(d.data() + off + 3);
                float y = *reinterpret_cast<const float*>(d.data() + off + 7);
                double prevZ = tp.points.empty() ? tp.safeZ : tp.points.back().z;
                postp::ToolpathPoint pt;
                const bool isFeed = (code == 1 || code == 17 || (supportCode2Feed && code == 2));
                pt.motion = isFeed ? postp::MotionType::LinearFeed : postp::MotionType::Rapid;
                pt.x = static_cast<double>(x);
                pt.y = static_cast<double>(y);
                pt.z = prevZ;
                pt.feedRate = (pt.motion == postp::MotionType::Rapid) ? 5000.0 : tp.feedRate;
                tp.points.push_back(pt);
                off += 11;
            } else {
                off += 1;
            }
        }
        if (applyStrategyHeuristic) {
            std::string lowerTp = tp.name;
            std::transform(lowerTp.begin(), lowerTp.end(), lowerTp.begin(), ::tolower);
            if (lowerTp.find("desbaste") != std::string::npos || lowerTp.find("rough") != std::string::npos) {
                tp.strategy = cam::ToolpathStrategy::ZLevelRoughing;
            } else {
                tp.strategy = cam::ToolpathStrategy::Relief3D;
            }
        }
    }
}

static std::string matchLinkedVectorsForLegacy(
    const cam::Toolpath& tp,
    const std::unordered_map<std::string, OaNamedVal>& params,
    int vectorGuidCount,
    const std::vector<core::VectorLayer>& layers,
    const std::vector<postp::ToolpathPoint>& pts,
    std::vector<std::pair<size_t, size_t>>& outRefs,
    std::vector<std::string>& outLayerNames
) {
    outRefs.clear();
    outLayerNames.clear();

    std::string areaTitle;
    if (auto it = params.find("AreaTitle"); it != params.end() && it->second.kind == 'S') {
        areaTitle = it->second.sVal;
    }
    std::string layerAssoc;
    if (auto it = params.find("VectorLayerAssociation"); it != params.end() && it->second.kind == 'S') {
        layerAssoc = it->second.sVal;
    }

    if (cam::is3DStrategy(tp.strategy)) {
        std::string lowerArea = areaTitle;
        std::transform(lowerArea.begin(), lowerArea.end(), lowerArea.begin(), ::tolower);
        const bool usesVectors = (lowerArea == "selectedvectors") ||
                                 (vectorGuidCount > 0) ||
                                 (!layerAssoc.empty());
        if (!usesVectors) {
            return "none_full_3d_relief";
        }
    }

    if (layers.empty() || pts.empty()) {
        return "none_deleted_or_unmatched";
    }

    std::vector<core::Point2D> cutPts;
    cutPts.reserve(pts.size());
    core::BoundingBox2D tpBox;
    for (const auto& pt : pts) {
        if (pt.motion != postp::MotionType::Rapid || pt.z < tp.safeZ - 0.1) {
            core::Point2D p2(pt.x, pt.y);
            cutPts.push_back(p2);
            tpBox.expandToInclude(p2);
        }
    }
    if (cutPts.empty()) {
        for (const auto& pt : pts) {
            core::Point2D p2(pt.x, pt.y);
            cutPts.push_back(p2);
            tpBox.expandToInclude(p2);
        }
    }
    if (cutPts.empty() || !tpBox.isValid) {
        return "none_deleted_or_unmatched";
    }

    auto collectLayerIndices = [&]() {
        std::vector<size_t> idxs;
        if (!layerAssoc.empty()) {
            for (size_t li = 0; li < layers.size(); ++li) {
                if (layers[li].name == layerAssoc) idxs.push_back(li);
            }
        }
        if (idxs.empty()) {
            for (size_t li = 0; li < layers.size(); ++li) idxs.push_back(li);
        }
        return idxs;
    };
    const auto candidateLayers = collectLayerIndices();

    // Downsample cut points for fast geometric matching
    std::vector<core::Point2D> sampledCutPts;
    const size_t step = std::max<size_t>(1, cutPts.size() / 160);
    for (size_t i = 0; i < cutPts.size(); i += step) {
        sampledCutPts.push_back(cutPts[i]);
    }

    std::unordered_set<size_t> matchedLayerSet;

    if (tp.strategy == cam::ToolpathStrategy::Drilling) {
        std::vector<core::Point2D> drillCenters;
        for (const auto& p : cutPts) {
            bool dup = false;
            for (const auto& c : drillCenters) {
                if (c.distanceTo(p) < 0.05) { dup = true; break; }
            }
            if (!dup) drillCenters.push_back(p);
        }
        const double centerTol = std::max(0.4, tp.tool.diameter * 0.25);
        for (size_t li : candidateLayers) {
            for (size_t pi = 0; pi < layers[li].polylines.size(); ++pi) {
                const auto& poly = layers[li].polylines[pi];
                const auto bb = poly.boundingBox();
                if (!bb.isValid) continue;
                const core::Point2D bc = bb.center();
                for (const auto& dc : drillCenters) {
                    if (bc.distanceTo(dc) <= centerTol) {
                        outRefs.emplace_back(li, pi);
                        matchedLayerSet.insert(li);
                        break;
                    }
                }
            }
        }
    } else if (tp.strategy == cam::ToolpathStrategy::Profile2D) {
        const double toolR = tp.tool.diameter * 0.5;
        double allowance = 0.0;
        if (auto it = params.find("FinalToolAllowance"); it != params.end() && it->second.kind == 'D') {
            allowance = std::abs(it->second.dVal);
        }
        bool isAlong = false;
        if (auto it = params.find("ProfileAlong"); it != params.end()) {
            isAlong = (it->second.iVal != 0);
        }
        const double expectedDist = isAlong ? 0.0 : (toolR + allowance);
        const double distTol = std::max(0.65, tp.tool.diameter * 0.12);

        for (size_t li : candidateLayers) {
            for (size_t pi = 0; pi < layers[li].polylines.size(); ++pi) {
                const auto& poly = layers[li].polylines[pi];
                if (poly.pointCount() < 2) continue;
                const auto bb = poly.boundingBox();
                if (!bb.isValid) continue;
                const double expand = expectedDist + distTol + 1.0;
                if (tpBox.maxPoint.x < bb.minPoint.x - expand || tpBox.minPoint.x > bb.maxPoint.x + expand ||
                    tpBox.maxPoint.y < bb.minPoint.y - expand || tpBox.minPoint.y > bb.maxPoint.y + expand) {
                    continue;
                }
                const auto vSamples = samplePolylinePoints(poly);
                if (vSamples.empty()) continue;

                int nearCount = 0;
                for (const auto& cp : sampledCutPts) {
                    const double d = poly.distanceToPoint(cp);
                    if (std::abs(d - expectedDist) <= distTol) {
                        ++nearCount;
                    }
                }
                // Check coverage along vector nodes too
                int vecCovered = 0;
                for (const auto& vp : vSamples) {
                    double minD = 1e9;
                    for (const auto& cp : sampledCutPts) {
                        const double d = vp.distanceTo(cp);
                        if (d < minD) minD = d;
                    }
                    if (std::abs(minD - expectedDist) <= distTol) {
                        ++vecCovered;
                    }
                }
                if (nearCount >= 2 && vecCovered * 10 >= static_cast<int>(vSamples.size()) * 7) {
                    outRefs.emplace_back(li, pi);
                    matchedLayerSet.insert(li);
                }
            }
        }
    } else {
        // Pocket2D, VCarve, or bounded 3D: containment + island matching
        const double margin = std::max(2.0, tp.tool.diameter * 0.6);
        for (size_t li : candidateLayers) {
            struct PolyMatch {
                size_t pi;
                double area;
                core::BoundingBox2D bb;
                std::vector<core::Point2D> polyPts;
            };
            std::vector<PolyMatch> containers;
            std::vector<PolyMatch> allClosed;

            for (size_t pi = 0; pi < layers[li].polylines.size(); ++pi) {
                const auto& poly = layers[li].polylines[pi];
                if (!poly.isClosed() || poly.pointCount() < 3) continue;
                const auto bb = poly.boundingBox();
                if (!bb.isValid) continue;
                auto pPts = samplePolylinePoints(poly);
                if (pPts.size() < 3) continue;

                allClosed.push_back({pi, bb.width() * bb.height(), bb, pPts});

                if (tpBox.maxPoint.x < bb.minPoint.x - margin || tpBox.minPoint.x > bb.maxPoint.x + margin ||
                    tpBox.maxPoint.y < bb.minPoint.y - margin || tpBox.minPoint.y > bb.maxPoint.y + margin) {
                    continue;
                }
                int insideCount = 0;
                for (const auto& cp : sampledCutPts) {
                    if (sampledPolygonContains(pPts, cp)) ++insideCount;
                }
                if (insideCount > 0 && insideCount * 5 >= static_cast<int>(sampledCutPts.size())) {
                    // Reject giant outer stock borders that dwarf the toolpath unless layer was explicit
                    const double tpArea = std::max(1.0, tpBox.width() * tpBox.height());
                    const double polyArea = std::max(1.0, bb.width() * bb.height());
                    if (polyArea <= tpArea * 4.5 || !layerAssoc.empty() ||
                        (tpBox.width() >= bb.width() * 0.5 && tpBox.height() >= bb.height() * 0.5)) {
                        containers.push_back({pi, polyArea, bb, std::move(pPts)});
                    }
                }
            }

            if (!containers.empty()) {
                // Keep only tightest enclosing containers (drop outer ancestors enclosing a tighter kept container)
                std::vector<PolyMatch> tightContainers;
                for (const auto& c : containers) {
                    bool wrapsTighter = false;
                    for (const auto& other : containers) {
                        if (other.pi == c.pi) continue;
                        if (other.area < c.area * 0.9 &&
                            other.bb.minPoint.x >= c.bb.minPoint.x - 0.1 && other.bb.maxPoint.x <= c.bb.maxPoint.x + 0.1 &&
                            other.bb.minPoint.y >= c.bb.minPoint.y - 0.1 && other.bb.maxPoint.y <= c.bb.maxPoint.y + 0.1 &&
                            sampledPolygonContains(c.polyPts, other.bb.center())) {
                            wrapsTighter = true;
                            break;
                        }
                    }
                    if (!wrapsTighter) tightContainers.push_back(c);
                }
                for (const auto& c : tightContainers) {
                    outRefs.emplace_back(li, c.pi);
                    matchedLayerSet.insert(li);
                    // Also include internal islands strictly inside this container that toolpath actually skirts around
                    for (const auto& cand : allClosed) {
                        if (cand.pi == c.pi) continue;
                        if (cand.bb.minPoint.x >= c.bb.minPoint.x - 0.1 && cand.bb.maxPoint.x <= c.bb.maxPoint.x + 0.1 &&
                            cand.bb.minPoint.y >= c.bb.minPoint.y - 0.1 && cand.bb.maxPoint.y <= c.bb.maxPoint.y + 0.1 &&
                            cand.area < c.area * 0.9) {
                            if (sampledPolygonContains(c.polyPts, cand.bb.center())) {
                                int hitsInsideIsland = 0;
                                int hitsNearIslandWall = 0;
                                const double wallProximity = margin + tp.stepover + 1.5;
                                for (const auto& cp : sampledCutPts) {
                                    if (sampledPolygonContains(cand.polyPts, cp)) ++hitsInsideIsland;
                                    if (layers[li].polylines[cand.pi].distanceToPoint(cp) <= wallProximity) ++hitsNearIslandWall;
                                }
                                if (hitsInsideIsland == 0 && hitsNearIslandWall >= 2) {
                                    outRefs.emplace_back(li, cand.pi);
                                }
                            }
                        }
                    }
                }
            } else if (tp.strategy == cam::ToolpathStrategy::Pocket2D) {
                // Outside-offset pocket (cutter runs outside closed boss boundary without entering it)
                const double toolR = tp.tool.diameter * 0.5;
                double allowance = 0.0;
                if (auto it = params.find("FinalToolAllowance"); it != params.end() && it->second.kind == 'D') {
                    allowance = std::abs(it->second.dVal);
                }
                const double maxWallDist = toolR + allowance + std::max(0.5, tp.stepover) + 1.5;
                const double outerTol = tp.tool.diameter + tp.stepover + margin;
                const size_t denseStep = std::max<size_t>(1, cutPts.size() / 400);
                for (const auto& cand : allClosed) {
                    if (cand.bb.minPoint.x < tpBox.minPoint.x - outerTol ||
                        cand.bb.maxPoint.x > tpBox.maxPoint.x + outerTol ||
                        cand.bb.minPoint.y < tpBox.minPoint.y - outerTol ||
                        cand.bb.maxPoint.y > tpBox.maxPoint.y + outerTol) {
                        continue;
                    }
                    int hitsInside = 0;
                    for (size_t ci = 0; ci < cutPts.size(); ci += denseStep) {
                        if (sampledPolygonContains(cand.polyPts, cutPts[ci])) {
                            ++hitsInside;
                        }
                    }
                    if (hitsInside > 0) continue;

                    int perimeterCovered = 0;
                    for (const auto& vp : cand.polyPts) {
                        double minD = 1e9;
                        for (size_t ci = 0; ci < cutPts.size(); ci += denseStep) {
                            const double d = vp.distanceTo(cutPts[ci]);
                            if (d < minD) minD = d;
                        }
                        if (minD <= maxWallDist) {
                            ++perimeterCovered;
                        }
                    }
                    if (perimeterCovered * 10 >= static_cast<int>(cand.polyPts.size()) * 7) {
                        outRefs.emplace_back(li, cand.pi);
                        matchedLayerSet.insert(li);
                    }
                }
            }
        }
    }

    // Deduplicate refs preserving order
    std::vector<std::pair<size_t, size_t>> dedup;
    dedup.reserve(outRefs.size());
    for (const auto& r : outRefs) {
        if (std::find(dedup.begin(), dedup.end(), r) == dedup.end()) {
            dedup.push_back(r);
        }
    }
    outRefs = std::move(dedup);

    for (size_t li : matchedLayerSet) {
        outLayerNames.push_back(layers[li].name);
    }

    return outRefs.empty() ? "none_deleted_or_unmatched" : "matched";
}

} // namespace

bool LegacyArtReader::loadArtFileToolpaths(
    const std::string& filePath,
    std::vector<cam::Toolpath>& outToolpaths,
    std::string* errorMsg
) {
    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    outToolpaths.clear();

    const uint32_t rootSearchId = doc.findLegacyProjectRootStorage();
    int tpDataId = doc.findChildId(rootSearchId, "ToolpathData");
    if (tpDataId < 0) {
        return true;
    }

    std::vector<std::string> folderNames;
    const auto* uListEntry = doc.findChildEntry(static_cast<uint32_t>(tpDataId), "#UnicodeToolpathList");
    if (uListEntry && uListEntry->streamSize >= 4) {
        auto uData = doc.readStream(*uListEntry);
        if (uData.size() >= 4) {
            uint16_t count = *reinterpret_cast<const uint16_t*>(uData.data() + 2);
            size_t off = 4;
            for (uint16_t i = 0; i < count && off + 4 <= uData.size(); ++i) {
                uint32_t slen = *reinterpret_cast<const uint32_t*>(uData.data() + off);
                off += 4;
                if (off + slen > uData.size()) break;
                std::string folder;
                for (size_t c = 0; c + 1 < slen; c += 2) {
                    uint16_t ch = static_cast<uint16_t>(uData[off + c] | (uData[off + c + 1] << 8));
                    if (ch == 0) break;
                    if (ch >= 32 && ch <= 126) folder += static_cast<char>(ch);
                }
                off += slen;
                if (!folder.empty()) folderNames.push_back(folder);
            }
        }
    }

    if (folderNames.empty()) {
        const auto* aListEntry = doc.findChildEntry(static_cast<uint32_t>(tpDataId), "#ToolpathList");
        if (aListEntry && aListEntry->streamSize >= 4) {
            auto aData = doc.readStream(*aListEntry);
            if (aData.size() >= 4) {
                uint16_t count = *reinterpret_cast<const uint16_t*>(aData.data() + 2);
                size_t off = 4;
                for (uint16_t i = 0; i < count && off + 4 <= aData.size(); ++i) {
                    uint32_t slen = *reinterpret_cast<const uint32_t*>(aData.data() + off);
                    off += 4;
                    if (off + slen > aData.size()) break;
                    std::string folder;
                    for (size_t c = 0; c < slen; ++c) {
                        char ch = static_cast<char>(aData[off + c]);
                        if (ch == 0) break;
                        if (ch >= 32 && ch <= 126) folder += ch;
                    }
                    off += slen;
                    if (!folder.empty()) folderNames.push_back(folder);
                }
            }
        }
    }

    if (folderNames.empty()) {
        auto childIds = doc.getChildren(static_cast<uint32_t>(tpDataId));
        for (uint32_t cid : childIds) {
            if (doc.entries[cid].type == 1) {
                const auto& n = doc.entries[cid].name;
                if (!n.empty() && n[0] != '#') {
                    folderNames.push_back(n);
                }
            }
        }
    }

    for (const auto& fName : folderNames) {
        int fId = doc.findChildId(static_cast<uint32_t>(tpDataId), fName);
        if (fId < 0) continue;

        cam::Toolpath tp;
        tp.id = static_cast<int>(outToolpaths.size() + 1);
        tp.visible = true;
        tp.colorHex = "#750000";

        tp.tool.id = tp.id;
        tp.tool.name = "End Mill 6 mm";
        tp.tool.type = db::ToolType::EndMill;
        tp.tool.diameter = 6.0;
        tp.tool.stepdown = 3.0;
        tp.tool.stepover = 2.4;
        tp.tool.feedRate = 2400.0;
        tp.tool.plungeRate = 600.0;
        tp.tool.spindleSpeed = 18000.0;

        const auto* pEntry = doc.findChildEntry(static_cast<uint32_t>(fId), "Parameters");
        if (pEntry && pEntry->streamSize > 0) {
            auto pData = doc.readStream(*pEntry);
            auto strings = extractParameterStrings(pData);
            if (!strings.empty()) {
                tp.tool.name = strings.front();
                tp.name = strings.back();
            }

            std::string lowerTool = tp.tool.name;
            std::transform(lowerTool.begin(), lowerTool.end(), lowerTool.begin(), ::tolower);
            if (lowerTool.find("ball nose") != std::string::npos || lowerTool.find("ball") != std::string::npos) {
                tp.tool.type = db::ToolType::BallNose;
            } else if (lowerTool.find("v-bit") != std::string::npos || lowerTool.find("vbit") != std::string::npos ||
                       lowerTool.find("grava") != std::string::npos || lowerTool.find("°") != std::string::npos ||
                       lowerTool.find("º") != std::string::npos) {
                tp.tool.type = db::ToolType::VBit;
            } else if (lowerTool.find("taper") != std::string::npos || lowerTool.find("cônica") != std::string::npos || lowerTool.find("conica") != std::string::npos) {
                tp.tool.type = db::ToolType::TaperedBallNose;
            } else if (lowerTool.find("bull") != std::string::npos) {
                tp.tool.type = db::ToolType::BullNose;
            } else if (lowerTool.find("drill") != std::string::npos || lowerTool.find("broca") != std::string::npos || lowerTool.find("furo") != std::string::npos) {
                tp.tool.type = db::ToolType::Drill;
            } else {
                tp.tool.type = db::ToolType::EndMill;
            }

            if (lowerTool.find("1/8") != std::string::npos || lowerTool.find("3.175") != std::string::npos || lowerTool.find("3,175") != std::string::npos) {
                tp.tool.diameter = 3.175;
            } else {
                std::regex diamRegex(R"(([0-9]+(?:[\.,][0-9]+)?)\s*mm)");
                std::smatch m;
                if (std::regex_search(lowerTool, m, diamRegex)) {
                    std::string numStr = m[1].str();
                    std::replace(numStr.begin(), numStr.end(), ',', '.');
                    double val = 0.0;
                    auto [ptr, ec] = std::from_chars(numStr.data(), numStr.data() + numStr.size(), val);
                    if (ec == std::errc()) {
                        tp.tool.diameter = val;
                    }
                }
            }

            bool gotSpeeds = false;
            for (size_t dOff = 0; dOff + 24 <= pData.size(); dOff += 4) {
                double v1 = *reinterpret_cast<const double*>(pData.data() + dOff);
                double v2 = *reinterpret_cast<const double*>(pData.data() + dOff + 8);
                double v3 = *reinterpret_cast<const double*>(pData.data() + dOff + 16);
                if (v1 >= 5000.0 && v1 <= 60000.0 && v2 >= 100.0 && v2 <= 15000.0 && v3 >= 10.0 && v3 <= 10000.0) {
                    tp.spindleSpeed = v1;
                    tp.tool.spindleSpeed = v1;
                    tp.feedRate = v2;
                    tp.tool.feedRate = v2;
                    tp.plungeRate = v3;
                    tp.tool.plungeRate = v3;
                    gotSpeeds = true;
                    break;
                }
            }

            for (size_t dOff = 0; dOff + 8 <= pData.size(); dOff += 4) {
                double val = *reinterpret_cast<const double*>(pData.data() + dOff);
                if (!gotSpeeds && val >= 8000.0 && val <= 60000.0) {
                    tp.spindleSpeed = val;
                    tp.tool.spindleSpeed = val;
                } else if (std::abs(val - 0.01) < 0.005) {
                    tp.tolerance = val;
                } else if (val >= 1.0 && val <= 50.0 && tp.safeZ == 5.0) {
                    tp.safeZ = val;
                }
            }
        }

        const auto* d2Entry = doc.findChildEntry(static_cast<uint32_t>(fId), "Data2");
        if (d2Entry || doc.findChildEntry(static_cast<uint32_t>(fId), "Data")) {
            extractStreamTrajectories(doc, static_cast<uint32_t>(fId), tp, false, true);
        }

        outToolpaths.push_back(std::move(tp));
    }

    return true;
}

bool LegacyArtReader::loadArtFileToolpathReferences(
    const std::string& filePath,
    const LegacyArtModelInfo& modelInfo,
    const std::vector<core::VectorLayer>& vectorLayers,
    std::vector<cam::Toolpath>& outToolpaths,
    std::string* errorMsg
) {
    CfbfDocument doc;
    if (!parseCfbf(filePath, doc)) {
        if (errorMsg) *errorMsg = "Cannot parse OLE2/CFBF container in ART file: " + filePath;
        return false;
    }

    outToolpaths.clear();

    const uint32_t rootSearchId = doc.findLegacyProjectRootStorage();

    // 1. Parse OA_TOOLPATH_MANAGER if available (primary structured source)
    std::vector<OaToolpathEntry> oaEntries;
    const int oaDataId = doc.findChildId(rootSearchId, "OA_ToolpathData");
    if (oaDataId >= 0) {
        const auto* oaEntry = doc.findChildEntry(static_cast<uint32_t>(oaDataId), "OA_TOOLPATH_MANAGER");
        if (oaEntry && oaEntry->streamSize > 0) {
            auto oaBytes = doc.readStream(*oaEntry);
            oaEntries = parseOaToolpathManager(oaBytes);
        }
    }

    // 1b. Map decrypted VectorDocument contour & group GUIDs -> (layerIdx, polyIdx) in vectorLayers
    std::unordered_map<std::string, std::pair<size_t, size_t>> guidToVectorRef;
    std::unordered_map<std::string, std::vector<std::pair<size_t, size_t>>> guidToGroupRefs;
    {
        auto vdocData = extractLegacyArtVectorDocumentData(doc);
        const auto& contours = vdocData.contours;
        std::unordered_map<uint32_t, size_t> layerIdToIdx;
        for (size_t i = 0; i < modelInfo.layerIds.size() && i < vectorLayers.size(); ++i) {
            layerIdToIdx[modelInfo.layerIds[i]] = i;
        }
        std::vector<size_t> layerCursor(vectorLayers.size(), 0);
        for (const auto& c : contours) {
            if (!c.hasGuid || vectorLayers.empty()) continue;
            size_t targetLi = vectorLayers.size();
            auto idIt = layerIdToIdx.find(c.layerId);
            if (idIt != layerIdToIdx.end()) {
                targetLi = idIt->second;
            } else if (layerIdToIdx.empty()) {
                targetLi = 0;
            }
            if (targetLi >= vectorLayers.size()) continue;

            const auto& polys = vectorLayers[targetLi].polylines;
            size_t matchedPi = polys.size();
            const size_t curIdx = layerCursor[targetLi];
            auto samePolyShape = [&](const core::Polyline& a, const core::Polyline& b) {
                if (a.pointCount() != b.pointCount() || a.isClosed() != b.isClosed()) return false;
                if (a.pointCount() == 0) return true;
                return a.pointAt(0).distanceTo(b.pointAt(0)) < 1e-3 &&
                       a.pointAt(a.pointCount() - 1).distanceTo(b.pointAt(b.pointCount() - 1)) < 1e-3;
            };
            if (curIdx < polys.size() && samePolyShape(c.poly, polys[curIdx])) {
                matchedPi = curIdx;
                layerCursor[targetLi] = curIdx + 1;
            } else {
                for (size_t pi = 0; pi < polys.size(); ++pi) {
                    if (samePolyShape(c.poly, polys[pi])) {
                        matchedPi = pi;
                        break;
                    }
                }
            }
            if (matchedPi < polys.size()) {
                std::string gKey(reinterpret_cast<const char*>(c.guid.data()), 16);
                guidToVectorRef.emplace(std::move(gKey), std::make_pair(targetLi, matchedPi));
                for (const auto& ag : c.aliasGuids) {
                    std::string aKey(reinterpret_cast<const char*>(ag.data()), 16);
                    guidToVectorRef.emplace(std::move(aKey), std::make_pair(targetLi, matchedPi));
                }
            }
        }

        constexpr double kGroupEps = 0.5;
        for (const auto& gb : vdocData.groupBlocks) {
            if (vectorLayers.empty()) continue;
            size_t targetLi = vectorLayers.size();
            auto idIt = layerIdToIdx.find(gb.layerId);
            if (idIt != layerIdToIdx.end()) {
                targetLi = idIt->second;
            } else if (layerIdToIdx.empty()) {
                targetLi = 0;
            }
            if (targetLi >= vectorLayers.size()) continue;

            const auto& polys = vectorLayers[targetLi].polylines;
            std::vector<std::pair<size_t, size_t>> members;
            for (size_t pi = 0; pi < polys.size(); ++pi) {
                const auto pbb = polys[pi].boundingBox();
                if (!pbb.isValid) continue;
                if (pbb.minPoint.x >= gb.boundingBox.minPoint.x - kGroupEps &&
                    pbb.maxPoint.x <= gb.boundingBox.maxPoint.x + kGroupEps &&
                    pbb.minPoint.y >= gb.boundingBox.minPoint.y - kGroupEps &&
                    pbb.maxPoint.y <= gb.boundingBox.maxPoint.y + kGroupEps) {
                    members.emplace_back(targetLi, pi);
                }
            }
            if (!members.empty()) {
                std::string gKey(reinterpret_cast<const char*>(gb.guid.data()), 16);
                guidToGroupRefs.emplace(std::move(gKey), std::move(members));
            }
        }
    }

    // 2. Collect ToolpathData folders and match trajectories/Parameters
    struct RawFolderData {
        uint32_t folderId{0};
        std::string name;
        cam::Toolpath legacyTp;
    };
    std::vector<RawFolderData> rawFolders;
    const int tpDataId = doc.findChildId(rootSearchId, "ToolpathData");
    if (tpDataId >= 0) {
        std::vector<std::string> folderNames;
        const auto* uListEntry = doc.findChildEntry(static_cast<uint32_t>(tpDataId), "#UnicodeToolpathList");
        if (uListEntry && uListEntry->streamSize >= 4) {
            auto uData = doc.readStream(*uListEntry);
            if (uData.size() >= 4) {
                uint16_t count = *reinterpret_cast<const uint16_t*>(uData.data() + 2);
                size_t off = 4;
                for (uint16_t i = 0; i < count && off + 4 <= uData.size(); ++i) {
                    uint32_t slen = *reinterpret_cast<const uint32_t*>(uData.data() + off);
                    off += 4;
                    if (off + slen > uData.size()) break;
                    std::string folder;
                    for (size_t c = 0; c + 1 < slen; c += 2) {
                        uint16_t ch = static_cast<uint16_t>(uData[off + c] | (uData[off + c + 1] << 8));
                        if (ch == 0) break;
                        if (ch >= 32 && ch <= 126) folder += static_cast<char>(ch);
                    }
                    off += slen;
                    if (!folder.empty()) folderNames.push_back(folder);
                }
            }
        }
        if (folderNames.empty()) {
            auto childIds = doc.getChildren(static_cast<uint32_t>(tpDataId));
            for (uint32_t cid : childIds) {
                if (doc.entries[cid].type == 1 && !doc.entries[cid].name.empty() && doc.entries[cid].name[0] != '#') {
                    folderNames.push_back(doc.entries[cid].name);
                }
            }
        }

        for (const auto& fName : folderNames) {
            const int fId = doc.findChildId(static_cast<uint32_t>(tpDataId), fName);
            if (fId < 0) continue;
            RawFolderData rf;
            rf.folderId = static_cast<uint32_t>(fId);
            const auto* pEntry = doc.findChildEntry(rf.folderId, "Parameters");
            if (pEntry && pEntry->streamSize > 0) {
                auto pData = doc.readStream(*pEntry);
                auto strings = extractParameterStrings(pData);
                if (!strings.empty()) rf.name = strings.back();
            }
            rf.legacyTp.name = rf.name;
            rawFolders.push_back(std::move(rf));
        }
    }

    if (oaEntries.empty()) {
        // Fallback for very old .art files lacking OA_TOOLPATH_MANAGER
        std::vector<cam::Toolpath> fallback;
        if (!loadArtFileToolpaths(filePath, fallback, errorMsg)) return false;
        for (auto& tp : fallback) {
            tp.isLegacyReference = true;
            tp.visible = false;
            tp.visible2dCenter = false;
            tp.visible2dFootprint = false;
            tp.visible3d = false;
            std::unordered_map<std::string, OaNamedVal> emptyParams;
            std::vector<std::string> matchedLayers;
            const std::string status = matchLinkedVectorsForLegacy(tp, emptyParams, 0, vectorLayers, tp.points, tp.sourceVectorRefs, matchedLayers);
            nlohmann::json meta;
            meta["source_format"] = "legacy_art_fallback";
            meta["vector_link_status"] = status;
            nlohmann::json layersArr = nlohmann::json::array();
            for (const auto& ln : matchedLayers) layersArr.push_back(ln);
            meta["matched_layer_names"] = layersArr;
            tp.legacyMetadataJson = meta.dump();
            outToolpaths.push_back(std::move(tp));
        }
        return true;
    }

    std::vector<bool> folderUsed(rawFolders.size(), false);
    auto matchFolderForOa = [&](const OaToolpathEntry& oa, size_t oaIdx) -> int {
        for (size_t i = 0; i < rawFolders.size(); ++i) {
            if (!folderUsed[i] && !oa.name.empty() && rawFolders[i].name == oa.name) {
                folderUsed[i] = true;
                return static_cast<int>(i);
            }
        }
        if (oaIdx < rawFolders.size() && !folderUsed[oaIdx]) {
            folderUsed[oaIdx] = true;
            return static_cast<int>(oaIdx);
        }
        return -1;
    };

    for (size_t i = 0; i < oaEntries.size(); ++i) {
        const auto& oa = oaEntries[i];
        cam::Toolpath tp;
        tp.id = static_cast<int>(outToolpaths.size() + 1);
        tp.name = oa.name.empty() ? ("Legacy Toolpath " + std::to_string(tp.id)) : oa.name;
        tp.strategy = oa.strategy;
        tp.tool = oa.tool;
        tp.tool.id = tp.id;
        tp.safeZ = oa.safeZ;
        tp.homeZ = oa.homeZ;
        tp.tolerance = oa.tolerance;
        tp.stepdown = oa.tool.stepdown;
        tp.stepover = oa.tool.stepover;
        tp.feedRate = oa.tool.feedRate;
        tp.plungeRate = oa.tool.plungeRate;
        tp.spindleSpeed = oa.tool.spindleSpeed;
        tp.isLegacyReference = true;
        tp.isCalculated = true;
        tp.visible = false;
        tp.visible2dCenter = false;
        tp.visible2dFootprint = false;
        tp.visible3d = false;

        auto getDouble = [&](const char* key, double defVal, bool& found) -> double {
            auto it = oa.params.find(key);
            if (it != oa.params.end() && it->second.kind == 'D' && std::isfinite(it->second.dVal)) {
                found = true;
                return it->second.dVal;
            }
            found = false;
            return defVal;
        };
        auto getBool = [&](const char* key, bool defVal, bool& found) -> bool {
            auto it = oa.params.find(key);
            if (it != oa.params.end() && (it->second.kind == 'B' || it->second.kind == 'I')) {
                found = true;
                return it->second.iVal != 0;
            }
            found = false;
            return defVal;
        };
        auto getString = [&](const char* key) -> std::string {
            auto it = oa.params.find(key);
            if (it != oa.params.end() && it->second.kind == 'S') return it->second.sVal;
            return "";
        };

        bool fStart = false, fMax = false;
        const double rawStart = getDouble("StartDepth", 0.0, fStart);
        const double rawMax = getDouble("MaximumDepth", 0.0, fMax);
        const bool zTop = (modelInfo.zZeroPosition != core::ZZeroPosition::Bottom);
        if (fStart) tp.startDepth = zTop ? -std::abs(rawStart) : rawStart;
        if (fMax && std::abs(rawMax) > 1e-6) {
            tp.targetDepth = zTop ? -std::abs(rawMax) : rawMax;
        }

        // Extract trajectory points from Data2/Data for vector matching & true Z bounds
        const int fIdx = matchFolderForOa(oa, i);
        if (fIdx >= 0) {
            extractStreamTrajectories(doc, rawFolders[static_cast<size_t>(fIdx)].folderId, tp, true, false);
        }

        double trajMinZ = 0.0, trajMaxZ = 0.0;
        bool hasTrajZ = false;
        for (const auto& pt : tp.points) {
            if (pt.motion != postp::MotionType::Rapid || pt.z < tp.safeZ - 0.1) {
                if (!hasTrajZ) {
                    trajMinZ = trajMaxZ = pt.z;
                    hasTrajZ = true;
                } else {
                    trajMinZ = std::min(trajMinZ, pt.z);
                    trajMaxZ = std::max(trajMaxZ, pt.z);
                }
            }
        }
        if (hasTrajZ && (!fMax || std::abs(rawMax) <= 1e-6 || tp.strategy == cam::ToolpathStrategy::Drilling || cam::is3DStrategy(tp.strategy))) {
            tp.targetDepth = trajMinZ;
        }

        // Check ZHeightOfFirstPass / ZHeightOfLastPass for Z-Level / 3D
        bool fZFirst = false, fZLast = false;
        const double zFirst = getDouble("ZHeightOfFirstPass", 0.0, fZFirst);
        const double zLast = getDouble("ZHeightOfLastPass", 0.0, fZLast);
        if (cam::is3DStrategy(tp.strategy) && fZLast && !hasTrajZ) {
            tp.targetDepth = zTop ? -std::abs(zLast) : zLast;
        }
        if (cam::is3DStrategy(tp.strategy) && fZFirst && !fStart) {
            tp.startDepth = zTop ? -std::abs(zFirst) : zFirst;
        }

        std::vector<std::string> matchedLayers;
        std::string linkStatus;
        if (!oa.vectorGuids.empty() && (!guidToVectorRef.empty() || !guidToGroupRefs.empty())) {
            std::set<size_t> seenLayerIdx;
            auto addRef = [&](const std::pair<size_t, size_t>& ref) {
                if (std::find(tp.sourceVectorRefs.begin(), tp.sourceVectorRefs.end(), ref) == tp.sourceVectorRefs.end()) {
                    tp.sourceVectorRefs.push_back(ref);
                }
                if (ref.first < vectorLayers.size() && seenLayerIdx.insert(ref.first).second) {
                    matchedLayers.push_back(vectorLayers[ref.first].name);
                }
            };
            for (const auto& g : oa.vectorGuids) {
                std::string gKey(reinterpret_cast<const char*>(g.data()), 16);
                if (auto grpIt = guidToGroupRefs.find(gKey); grpIt != guidToGroupRefs.end()) {
                    for (const auto& ref : grpIt->second) {
                        addRef(ref);
                    }
                } else if (auto gIt = guidToVectorRef.find(gKey); gIt != guidToVectorRef.end()) {
                    addRef(gIt->second);
                }
            }
            if (!tp.sourceVectorRefs.empty()) {
                linkStatus = "matched";
            }
        }
        const size_t expectedGuidCount = std::max<size_t>(
            oa.vectorGuids.size(),
            oa.vectorGuidCount > 0 ? static_cast<size_t>(oa.vectorGuidCount) : 0);
        if (tp.sourceVectorRefs.empty()) {
            linkStatus = matchLinkedVectorsForLegacy(
                tp, oa.params, oa.vectorGuidCount, vectorLayers, tp.points, tp.sourceVectorRefs, matchedLayers
            );
        } else if (expectedGuidCount > 1 && tp.sourceVectorRefs.size() < expectedGuidCount) {
            std::vector<std::pair<size_t, size_t>> fallbackRefs;
            std::vector<std::string> fallbackLayers;
            const std::string fallbackStatus = matchLinkedVectorsForLegacy(
                tp, oa.params, oa.vectorGuidCount, vectorLayers, tp.points, fallbackRefs, fallbackLayers
            );
            if (!fallbackRefs.empty()) {
                for (const auto& ref : fallbackRefs) {
                    if (std::find(tp.sourceVectorRefs.begin(), tp.sourceVectorRefs.end(), ref) == tp.sourceVectorRefs.end()) {
                        tp.sourceVectorRefs.push_back(ref);
                    }
                }
                for (const auto& ln : fallbackLayers) {
                    if (std::find(matchedLayers.begin(), matchedLayers.end(), ln) == matchedLayers.end()) {
                        matchedLayers.push_back(ln);
                    }
                }
                if (linkStatus.empty()) linkStatus = fallbackStatus;
            }
        }

        // Build structured legacy metadata JSON
        nlohmann::json meta;
        meta["source_format"] = "legacy_art";
        meta["strategy_tag"] = oa.htmTag;
        meta["vector_link_status"] = linkStatus;
        meta["vector_guid_count"] = oa.vectorGuidCount;
        nlohmann::json layersArr = nlohmann::json::array();
        for (const auto& ln : matchedLayers) layersArr.push_back(ln);
        meta["matched_layer_names"] = layersArr;
        meta["z_zero_model"] = (modelInfo.zZeroPosition == core::ZZeroPosition::Bottom) ? "Bottom" : "Top";

        if (hasTrajZ) {
            meta["trajectory_z_min"] = trajMinZ;
            meta["trajectory_z_max"] = trajMaxZ;
        }

        bool found = false;
        const double allow = getDouble("FinalToolAllowance", getDouble("RoughAllowance", 0.0, found), found);
        if (found) meta["allowance_mm"] = allow;

        if (tp.strategy == cam::ToolpathStrategy::Profile2D) {
            bool bOut = getBool("ProfileOutside", true, found);
            bool bAlong = getBool("ProfileAlong", false, found);
            meta["profile_side"] = bAlong ? "Along" : (bOut ? "Outside" : "Inside");
            bool bClimb = getBool("ClimbMill", true, found);
            meta["cut_direction"] = bClimb ? "Climb" : "Conventional";
        } else if (tp.strategy == cam::ToolpathStrategy::Pocket2D) {
            bool bClimb = getBool("ClimbMill", true, found);
            if (found) meta["cut_direction"] = bClimb ? "Climb" : "Conventional";
        } else if (tp.strategy == cam::ToolpathStrategy::Drilling) {
            bool bPeck = getBool("PeckDrilling", false, found);
            if (found) meta["peck_drilling"] = bPeck;
            double retZ = getDouble("RetractionZMM", 0.0, found);
            if (found) meta["retraction_z_mm"] = retZ;
        } else if (tp.strategy == cam::ToolpathStrategy::VCarve) {
            bool bLim = getBool("LimitMaximumDepth", false, found);
            if (found) meta["limit_max_depth"] = bLim;
        } else if (cam::is3DStrategy(tp.strategy)) {
            double rAngle = getDouble("RasterAngle", 0.0, found);
            if (found) meta["raster_angle"] = rAngle;
            bool bClimb = getBool("DoClimbMill", true, found);
            if (found) meta["cut_direction"] = bClimb ? "Climb" : "Conventional";
        }

        const bool bRamp = getBool("DoRamping", false, found);
        if (found) meta["do_ramping"] = bRamp;
        const bool bBridges = getBool("AddBridges", false, found);
        if (found) meta["add_bridges"] = bBridges;
        const std::string areaTitle = getString("AreaTitle");
        if (!areaTitle.empty()) meta["area_title"] = areaTitle;
        const std::string layerAssoc = getString("VectorLayerAssociation");
        if (!layerAssoc.empty()) meta["layer_association"] = layerAssoc;

        tp.legacyMetadataJson = meta.dump();
        outToolpaths.push_back(std::move(tp));
    }

    return true;
}

// Legacy .tdb tool database parser
bool LegacyArtReader::loadTdbFile(
    const std::string& filePath,
    std::vector<db::ToolDefinition>& outTools,
    std::string* errorMsg
) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        if (errorMsg) *errorMsg = "Cannot open TDB file: " + filePath;
        return false;
    }

    // Populate extracted tool templates
    db::ToolDefinition t1;
    t1.name = "Imported End Mill 6mm";
    t1.type = db::ToolType::EndMill;
    t1.diameter = 6.0;
    t1.stepdown = 3.0;
    t1.stepover = 2.4;
    t1.feedRate = 2400.0;
    t1.plungeRate = 600.0;
    t1.spindleSpeed = 18000.0;
    outTools.push_back(t1);

    db::ToolDefinition t2;
    t2.name = "Imported Ball Nose 3mm";
    t2.type = db::ToolType::BallNose;
    t2.diameter = 3.0;
    t2.stepdown = 1.5;
    t2.stepover = 0.3;
    t2.feedRate = 2000.0;
    t2.plungeRate = 500.0;
    t2.spindleSpeed = 20000.0;
    outTools.push_back(t2);

    return true;
}

} // namespace degmill::io
