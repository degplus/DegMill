// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "StlFileIO.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <fstream>
#include <locale>
#include <sstream>
#include <string_view>
#include <vector>

namespace degmill::relief {

namespace {

bool parseStlFromBuffer(const uint8_t* bytes, size_t fileSize, Mesh3D& outMesh, std::string* errorMsg) {
    outMesh.clear();
    if (!bytes || fileSize < 84) {
        if (errorMsg) *errorMsg = "File too small to be valid STL";
        return false;
    }

    uint32_t numTriangles = 0;
    std::memcpy(&numTriangles, bytes + 80, 4);
    const size_t expectedBinarySize = 84 + static_cast<size_t>(numTriangles) * 50;

    if (fileSize == expectedBinarySize) {
        outMesh.triangles.reserve(numTriangles);
        const uint8_t* ptr = bytes + 84;
        for (uint32_t i = 0; i < numTriangles; ++i) {
            float data[12];
            std::memcpy(data, ptr, 48);
            ptr += 50; // 48 bytes + 2 byte attribute count
            core::Point3D v0(data[3], data[4], data[5]);
            core::Point3D v1(data[6], data[7], data[8]);
            core::Point3D v2(data[9], data[10], data[11]);
            outMesh.triangles.emplace_back(v0, v1, v2);
        }
        return true;
    }

    std::string text(reinterpret_cast<const char*>(bytes), fileSize);
    std::istringstream in(text);
    std::string line;
    std::vector<core::Point3D> currentFacetVertices;

    while (std::getline(in, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        std::string trimmed = line.substr(start);

        if (trimmed.rfind("vertex", 0) == 0) {
            std::istringstream ss(trimmed.substr(6));
            ss.imbue(std::locale::classic());
            double x = 0.0, y = 0.0, z = 0.0;
            if (ss >> x >> y >> z) {
                currentFacetVertices.emplace_back(x, y, z);
            }
        } else if (trimmed.rfind("endfacet", 0) == 0) {
            if (currentFacetVertices.size() == 3) {
                outMesh.triangles.emplace_back(
                    currentFacetVertices[0],
                    currentFacetVertices[1],
                    currentFacetVertices[2]
                );
            }
            currentFacetVertices.clear();
        }
    }
    return !outMesh.empty();
}

inline void skipWs(const char*& p, const char* end) noexcept {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r')) {
        ++p;
    }
}

inline bool fastParseDouble(const char*& p, const char* end, double& outVal) noexcept {
    skipWs(p, end);
    if (p >= end) return false;
    if (*p == '+') ++p;
    auto [ptr, ec] = std::from_chars(p, end, outVal);
    if (ec == std::errc{}) {
        p = ptr;
        return true;
    }
    return false;
}

bool parseObjFromBuffer(const char* buf, size_t len, Mesh3D& outMesh, std::string* errorMsg) {
    try {
        outMesh.clear();
        std::vector<core::Point3D> positions;
        positions.reserve(std::max<size_t>(64, len / 64));
        outMesh.triangles.reserve(std::max<size_t>(64, len / 40));

        std::vector<int> faceIndices;
        faceIndices.reserve(16);

        const char* cur = buf;
        const char* const bufEnd = buf + len;

        while (cur < bufEnd) {
            const char* nl = static_cast<const char*>(std::memchr(cur, '\n', static_cast<size_t>(bufEnd - cur)));
            const char* lineEnd = nl ? nl : bufEnd;
            const char* p = cur;
            cur = nl ? (nl + 1) : bufEnd;

            skipWs(p, lineEnd);
            if (p + 2 >= lineEnd) continue;

            if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
                p += 2;
                double x = 0.0, y = 0.0, z = 0.0;
                if (fastParseDouble(p, lineEnd, x) &&
                    fastParseDouble(p, lineEnd, y) &&
                    fastParseDouble(p, lineEnd, z)) {
                    positions.emplace_back(x, y, z);
                }
            } else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
                p += 2;
                faceIndices.clear();
                while (p < lineEnd) {
                    skipWs(p, lineEnd);
                    if (p >= lineEnd) break;
                    const char* tokStart = p;
                    while (p < lineEnd && *p != ' ' && *p != '\t' && *p != '\r') {
                        ++p;
                    }
                    const char* slash = static_cast<const char*>(
                        std::memchr(tokStart, '/', static_cast<size_t>(p - tokStart))
                    );
                    const char* idxEnd = slash ? slash : p;
                    if (tokStart < idxEnd && *tokStart == '+') ++tokStart;
                    int idx = 0;
                    auto [ptr, ec] = std::from_chars(tokStart, idxEnd, idx);
                    if (ec == std::errc{} && ptr == idxEnd) {
                        if (idx > 0) {
                            faceIndices.push_back(idx - 1);
                        } else if (idx < 0) {
                            faceIndices.push_back(static_cast<int>(positions.size()) + idx);
                        }
                    }
                }

                const int posCount = static_cast<int>(positions.size());
                for (size_t i = 1; i + 1 < faceIndices.size(); ++i) {
                    const int i0 = faceIndices[0];
                    const int i1 = faceIndices[i];
                    const int i2 = faceIndices[i + 1];
                    if (i0 >= 0 && i0 < posCount &&
                        i1 >= 0 && i1 < posCount &&
                        i2 >= 0 && i2 < posCount) {
                        outMesh.triangles.emplace_back(positions[i0], positions[i1], positions[i2]);
                    }
                }
            }
        }

        return !outMesh.empty();
    } catch (const std::exception& e) {
        if (errorMsg) *errorMsg = std::string("Error parsing OBJ file: ") + e.what();
        return false;
    } catch (...) {
        if (errorMsg) *errorMsg = "Unknown error parsing OBJ file";
        return false;
    }
}

} // namespace

bool StlFileIO::importStl(const std::string& filePath, Mesh3D& outMesh, std::string* errorMsg) {
    outMesh.clear();
    std::ifstream in(filePath, std::ios::binary);
    if (!in) {
        if (errorMsg) *errorMsg = "Cannot open file: " + filePath;
        return false;
    }
    in.seekg(0, std::ios::end);
    const size_t fileSize = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(fileSize);
    if (fileSize > 0) {
        in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(fileSize));
    }
    return parseStlFromBuffer(buf.data(), buf.size(), outMesh, errorMsg);
}

bool StlFileIO::importStlFromData(const uint8_t* data, size_t sizeBytes, Mesh3D& outMesh, std::string* errorMsg) {
    return parseStlFromBuffer(data, sizeBytes, outMesh, errorMsg);
}

bool StlFileIO::importObj(const std::string& filePath, Mesh3D& outMesh, std::string* errorMsg) {
    outMesh.clear();
    std::ifstream in(filePath, std::ios::binary);
    if (!in) {
        if (errorMsg) *errorMsg = "Cannot open OBJ file: " + filePath;
        return false;
    }
    in.seekg(0, std::ios::end);
    const size_t fileSize = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::string buf(fileSize, '\0');
    if (fileSize > 0) {
        in.read(buf.data(), static_cast<std::streamsize>(fileSize));
    }
    return parseObjFromBuffer(buf.data(), buf.size(), outMesh, errorMsg);
}

bool StlFileIO::importObjFromData(const std::string& content, Mesh3D& outMesh, std::string* errorMsg) {
    outMesh.clear();
    return parseObjFromBuffer(content.data(), content.size(), outMesh, errorMsg);
}

bool StlFileIO::exportHeightfieldToStl(
    const HeightfieldMatrix& matrix,
    const std::string& filePath,
    bool binary,
    bool createSolidBase,
    double baseZ,
    std::string* errorMsg
) {
    if (matrix.width() < 2 || matrix.height() < 2) {
        if (errorMsg) *errorMsg = "Matrix too small for STL export";
        return false;
    }

    int w = matrix.width();
    int h = matrix.height();
    double dx = matrix.deltaX();
    double dy = matrix.deltaY();

    std::vector<Triangle3D> allTriangles;
    allTriangles.reserve(static_cast<size_t>(w - 1) * (h - 1) * (createSolidBase ? 4 : 2));

    // Top surface
    for (int y = 0; y < h - 1; ++y) {
        double y0 = static_cast<double>(y) * dy;
        double y1 = static_cast<double>(y + 1) * dy;
        for (int x = 0; x < w - 1; ++x) {
            double x0 = static_cast<double>(x) * dx;
            double x1 = static_cast<double>(x + 1) * dx;

            core::Point3D p00(x0, y0, matrix.get(x, y));
            core::Point3D p10(x1, y0, matrix.get(x + 1, y));
            core::Point3D p11(x1, y1, matrix.get(x + 1, y + 1));
            core::Point3D p01(x0, y1, matrix.get(x, y + 1));

            allTriangles.emplace_back(p00, p10, p11);
            allTriangles.emplace_back(p00, p11, p01);
        }
    }

    if (createSolidBase) {
        // Bottom surface at baseZ
        for (int y = 0; y < h - 1; ++y) {
            double y0 = static_cast<double>(y) * dy;
            double y1 = static_cast<double>(y + 1) * dy;
            for (int x = 0; x < w - 1; ++x) {
                double x0 = static_cast<double>(x) * dx;
                double x1 = static_cast<double>(x + 1) * dx;

                core::Point3D b00(x0, y0, baseZ);
                core::Point3D b10(x1, y0, baseZ);
                core::Point3D b11(x1, y1, baseZ);
                core::Point3D b01(x0, y1, baseZ);

                allTriangles.emplace_back(b00, b11, b10);
                allTriangles.emplace_back(b00, b01, b11);
            }
        }

        // South sidewall (y = 0)
        for (int x = 0; x < w - 1; ++x) {
            double x0 = static_cast<double>(x) * dx;
            double x1 = static_cast<double>(x + 1) * dx;
            core::Point3D t0(x0, 0.0, matrix.get(x, 0));
            core::Point3D t1(x1, 0.0, matrix.get(x + 1, 0));
            core::Point3D b0(x0, 0.0, baseZ);
            core::Point3D b1(x1, 0.0, baseZ);

            allTriangles.emplace_back(t0, b0, t1);
            allTriangles.emplace_back(t1, b0, b1);
        }

        // North sidewall (y = h - 1)
        double yTop = static_cast<double>(h - 1) * dy;
        for (int x = 0; x < w - 1; ++x) {
            double x0 = static_cast<double>(x) * dx;
            double x1 = static_cast<double>(x + 1) * dx;
            core::Point3D t0(x0, yTop, matrix.get(x, h - 1));
            core::Point3D t1(x1, yTop, matrix.get(x + 1, h - 1));
            core::Point3D b0(x0, yTop, baseZ);
            core::Point3D b1(x1, yTop, baseZ);

            allTriangles.emplace_back(t0, t1, b0);
            allTriangles.emplace_back(t1, b1, b0);
        }

        // West sidewall (x = 0)
        for (int y = 0; y < h - 1; ++y) {
            double y0 = static_cast<double>(y) * dy;
            double y1 = static_cast<double>(y + 1) * dy;
            core::Point3D t0(0.0, y0, matrix.get(0, y));
            core::Point3D t1(0.0, y1, matrix.get(0, y + 1));
            core::Point3D b0(0.0, y0, baseZ);
            core::Point3D b1(0.0, y1, baseZ);

            allTriangles.emplace_back(t0, t1, b0);
            allTriangles.emplace_back(t1, b1, b0);
        }

        // East sidewall (x = w - 1)
        double xRight = static_cast<double>(w - 1) * dx;
        for (int y = 0; y < h - 1; ++y) {
            double y0 = static_cast<double>(y) * dy;
            double y1 = static_cast<double>(y + 1) * dy;
            core::Point3D t0(xRight, y0, matrix.get(w - 1, y));
            core::Point3D t1(xRight, y1, matrix.get(w - 1, y + 1));
            core::Point3D b0(xRight, y0, baseZ);
            core::Point3D b1(xRight, y1, baseZ);

            allTriangles.emplace_back(t0, b0, t1);
            allTriangles.emplace_back(t1, b0, b1);
        }
    }

    if (binary) {
        std::ofstream out(filePath, std::ios::binary);
        if (!out) {
            if (errorMsg) *errorMsg = "Failed to open output file: " + filePath;
            return false;
        }

        char header[80]{};
        std::strncpy(header, "DEGMILL STL EXPORT", 79);
        out.write(header, 80);

        uint32_t triangleCount = static_cast<uint32_t>(allTriangles.size());
        out.write(reinterpret_cast<const char*>(&triangleCount), 4);

        for (const auto& tri : allTriangles) {
            float record[12] = {
                static_cast<float>(tri.normal.x), static_cast<float>(tri.normal.y), static_cast<float>(tri.normal.z),
                static_cast<float>(tri.v0.x), static_cast<float>(tri.v0.y), static_cast<float>(tri.v0.z),
                static_cast<float>(tri.v1.x), static_cast<float>(tri.v1.y), static_cast<float>(tri.v1.z),
                static_cast<float>(tri.v2.x), static_cast<float>(tri.v2.y), static_cast<float>(tri.v2.z)
            };
            out.write(reinterpret_cast<const char*>(record), sizeof(record));
            uint16_t attr = 0;
            out.write(reinterpret_cast<const char*>(&attr), 2);
        }
        return out.good();
    } else {
        std::ofstream out(filePath);
        if (!out) {
            if (errorMsg) *errorMsg = "Failed to open output file: " + filePath;
            return false;
        }

        out << "solid degmill_relief\n";
        for (const auto& tri : allTriangles) {
            out << "  facet normal " << tri.normal.x << " " << tri.normal.y << " " << tri.normal.z << "\n";
            out << "    outer loop\n";
            out << "      vertex " << tri.v0.x << " " << tri.v0.y << " " << tri.v0.z << "\n";
            out << "      vertex " << tri.v1.x << " " << tri.v1.y << " " << tri.v1.z << "\n";
            out << "      vertex " << tri.v2.x << " " << tri.v2.y << " " << tri.v2.z << "\n";
            out << "    endloop\n";
            out << "  endfacet\n";
        }
        out << "endsolid degmill_relief\n";
        return out.good();
    }
}

std::string StlFileIO::normalizeMeshExportPath(const std::string& filePath, MeshExportFormat format) {
    if (filePath.empty()) return {};

    const std::string targetExt = (format == MeshExportFormat::WavefrontObj) ? ".obj" : ".stl";
    auto endsWithCaseInsensitive = [](const std::string& str, const std::string& suffix) {
        if (str.size() < suffix.size()) return false;
        const size_t offset = str.size() - suffix.size();
        for (size_t i = 0; i < suffix.size(); ++i) {
            const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(str[offset + i])));
            const char b = static_cast<char>(std::tolower(static_cast<unsigned char>(suffix[i])));
            if (a != b) return false;
        }
        return true;
    };

    if (endsWithCaseInsensitive(filePath, targetExt)) {
        return filePath;
    }
    if (endsWithCaseInsensitive(filePath, ".stl") || endsWithCaseInsensitive(filePath, ".obj")) {
        return filePath.substr(0, filePath.size() - 4) + targetExt;
    }
    return filePath + targetExt;
}

} // namespace degmill::relief
