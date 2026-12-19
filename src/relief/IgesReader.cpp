// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "IgesReader.hpp"
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace degmill::relief {

namespace {

inline double parseIgesFloat(const std::string& str) {
    if (str.empty()) return 0.0;
    std::string s = str;
    s.erase(std::remove_if(s.begin(), s.end(), ::isspace), s.end());
    if (s.empty()) return 0.0;
    for (char& c : s) {
        if (c == 'D' || c == 'd') c = 'e';
    }
    try {
        return std::stod(s);
    } catch (...) {
        return 0.0;
    }
}

double coxDeBoor(double u, int k, int d, const std::vector<double>& knots) {
    if (d == 0) {
        if (knots[k] <= u && u < knots[k + 1]) return 1.0;
        if (u >= knots.back() && knots[k] <= u && u <= knots[k + 1] && knots[k] < knots[k + 1]) return 1.0;
        return 0.0;
    }
    double d1 = knots[k + d] - knots[k];
    double c1 = (d1 > 1e-12) ? ((u - knots[k]) / d1 * coxDeBoor(u, k, d - 1, knots)) : 0.0;

    double d2 = knots[k + d + 1] - knots[k + 1];
    double c2 = (d2 > 1e-12) ? ((knots[k + d + 1] - u) / d2 * coxDeBoor(u, k + 1, d - 1, knots)) : 0.0;

    return c1 + c2;
}

struct NurbsSurface {
    int k1{0}, k2{0}, m1{0}, m2{0};
    std::vector<double> knotsU;
    std::vector<double> knotsV;
    std::vector<double> weights;
    std::vector<core::Point3D> ctrlPts;
};

core::Point3D evalNurbsSurface(
    const NurbsSurface& s,
    double u, double v
) {
    double numX = 0.0, numY = 0.0, numZ = 0.0, den = 0.0;
    int idx = 0;
    for (int j = 0; j <= s.k2; ++j) {
        double bv = coxDeBoor(v, j, s.m2, s.knotsV);
        if (std::abs(bv) < 1e-12) {
            idx += (s.k1 + 1);
            continue;
        }
        for (int i = 0; i <= s.k1; ++i) {
            double bu = coxDeBoor(u, i, s.m1, s.knotsU);
            if (std::abs(bu) > 1e-12) {
                double w = s.weights[idx] * bu * bv;
                numX += s.ctrlPts[idx].x * w;
                numY += s.ctrlPts[idx].y * w;
                numZ += s.ctrlPts[idx].z * w;
                den += w;
            }
            idx++;
        }
    }
    if (den > 1e-12) {
        return core::Point3D(numX / den, numY / den, numZ / den);
    }
    return s.ctrlPts.empty() ? core::Point3D(0.0, 0.0, 0.0) : s.ctrlPts[0];
}

struct UVPoint {
    double u{0.0}, v{0.0};
};

bool pointInPolygon(const UVPoint& p, const std::vector<UVPoint>& poly) {
    if (poly.size() < 3) return false;
    bool inside = false;
    const size_t n = poly.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if (((poly[i].v > p.v) != (poly[j].v > p.v)) &&
            (p.u < (poly[j].u - poly[i].u) * (p.v - poly[i].v) / (poly[j].v - poly[i].v + 1e-18) + poly[i].u)) {
            inside = !inside;
        }
    }
    return inside;
}

std::vector<std::string> splitTokens(const std::string& str) {
    std::vector<std::string> tokens;
    tokens.reserve(32);
    std::stringstream ss(str);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        size_t first = tok.find_first_not_of(" \t\r\n");
        if (first != std::string::npos) {
            size_t last = tok.find_last_not_of(" \t\r\n;");
            tokens.push_back(tok.substr(first, last - first + 1));
        } else {
            tokens.push_back("");
        }
    }
    return tokens;
}

std::vector<UVPoint> sampleCurve2D(
    int dNum,
    const std::unordered_map<int, std::vector<std::string>>& records,
    int numPts = 6,
    int depth = 0
) {
    if (depth > 12) return {};
    auto it = records.find(dNum);
    if (it == records.end() || it->second.empty()) return {};

    const auto& toks = it->second;
    const std::string& etype = toks[0];
    std::vector<UVPoint> pts;

    if (etype == "110") { // Line
        if (toks.size() >= 6) {
            double u1 = parseIgesFloat(toks[1]), v1 = parseIgesFloat(toks[2]);
            double u2 = parseIgesFloat(toks[4]), v2 = parseIgesFloat(toks[5]);
            pts.push_back({u1, v1});
            pts.push_back({u2, v2});
        }
    } else if (etype == "100") { // Circular Arc
        if (toks.size() >= 8) {
            double uc = parseIgesFloat(toks[2]), vc = parseIgesFloat(toks[3]);
            double us = parseIgesFloat(toks[4]), vs = parseIgesFloat(toks[5]);
            double ut = parseIgesFloat(toks[6]), vt = parseIgesFloat(toks[7]);
            double r  = std::hypot(us - uc, vs - vc);
            double a1 = std::atan2(vs - vc, us - uc);
            double a2 = std::atan2(vt - vc, ut - uc);
            if (a2 <= a1) a2 += 2.0 * M_PI;
            int steps = std::max(4, numPts);
            for (int i = 0; i <= steps; ++i) {
                double t = a1 + (a2 - a1) * (static_cast<double>(i) / steps);
                pts.push_back({uc + r * std::cos(t), vc + r * std::sin(t)});
            }
        }
    } else if (etype == "126") { // Rational B-Spline Curve
        if (toks.size() >= 10) {
            int k1 = std::stoi(toks[1]);
            int m1 = std::stoi(toks[2]);
            int nKnots = k1 + m1 + 2;
            int nCtrl  = k1 + 1;
            if (toks.size() >= static_cast<size_t>(7 + nKnots + nCtrl + nCtrl * 3 + 2)) {
                std::vector<double> knots(nKnots);
                for (int i = 0; i < nKnots; ++i) knots[i] = parseIgesFloat(toks[7 + i]);

                std::vector<double> weights(nCtrl);
                for (int i = 0; i < nCtrl; ++i) weights[i] = parseIgesFloat(toks[7 + nKnots + i]);

                size_t ptOff = 7 + nKnots + nCtrl;
                std::vector<UVPoint> ctrlPts(nCtrl);
                for (int i = 0; i < nCtrl; ++i) {
                    ctrlPts[i].u = parseIgesFloat(toks[ptOff + i * 3]);
                    ctrlPts[i].v = parseIgesFloat(toks[ptOff + i * 3 + 1]);
                }
                double v0 = parseIgesFloat(toks[ptOff + nCtrl * 3]);
                double v1 = parseIgesFloat(toks[ptOff + nCtrl * 3 + 1]);

                int steps = std::max(4, numPts);
                for (int s = 0; s <= steps; ++s) {
                    double uVal = v0 + (v1 - v0) * (static_cast<double>(s) / steps);
                    double den = 0.0, numU = 0.0, numV = 0.0;
                    for (int i = 0; i < nCtrl; ++i) {
                        double b = coxDeBoor(uVal, i, m1, knots);
                        if (std::abs(b) > 1e-12) {
                            double w = weights[i] * b;
                            numU += ctrlPts[i].u * w;
                            numV += ctrlPts[i].v * w;
                            den += w;
                        }
                    }
                    if (den > 1e-12) {
                        pts.push_back({numU / den, numV / den});
                    } else if (!ctrlPts.empty()) {
                        pts.push_back(ctrlPts[0]);
                    }
                }
            }
        }
    } else if (etype == "102") { // Composite Curve
        if (toks.size() >= 2) {
            int nSegs = std::stoi(toks[1]);
            for (int s = 0; s < nSegs && (2 + s) < static_cast<int>(toks.size()); ++s) {
                int subD = std::stoi(toks[2 + s]);
                auto subPts = sampleCurve2D(subD, records, numPts, depth + 1);
                if (pts.empty()) {
                    pts.insert(pts.end(), subPts.begin(), subPts.end());
                } else if (!subPts.empty()) {
                    pts.insert(pts.end(), subPts.begin() + 1, subPts.end());
                }
            }
        }
    }

    return pts;
}

} // anonymous namespace

bool IgesReader::importIges(
    const std::string& filePath,
    Mesh3D& outMesh,
    std::string* errorMsg
) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        if (errorMsg) *errorMsg = "Could not open IGES file: " + filePath;
        return false;
    }

    // Map Parameter lines by D sequence number (found in columns 64-72 of each P line)
    std::unordered_map<int, std::string> pDataByD;
    pDataByD.reserve(2048);

    std::string line;
    int currentD = -1;
    std::string currentRecord;
    currentRecord.reserve(1024);

    while (std::getline(file, line)) {
        if (line.size() >= 73 && line[72] == 'P') {
            std::string sub = line.substr(0, std::min<size_t>(64, line.size()));
            std::string dStr = (line.size() >= 72) ? line.substr(64, 8) : "";
            int dNum = -1;
            try {
                dNum = std::stoi(dStr);
            } catch (...) {
                dNum = currentD;
            }

            if (dNum != currentD) {
                if (currentD > 0 && !currentRecord.empty()) {
                    pDataByD[currentD] = currentRecord;
                }
                currentD = dNum;
                currentRecord = sub;
            } else {
                currentRecord.append(sub);
            }
        }
    }
    if (currentD > 0 && !currentRecord.empty()) {
        pDataByD[currentD] = currentRecord;
    }

    if (pDataByD.empty()) {
        if (errorMsg) *errorMsg = "No Parameter (P) section records found in IGES file.";
        return false;
    }

    // Parse records into token lists
    std::unordered_map<int, std::vector<std::string>> recordsTokens;
    recordsTokens.reserve(pDataByD.size());
    for (const auto& [dNum, txt] : pDataByD) {
        size_t semi = txt.find(';');
        std::string clean = (semi != std::string::npos) ? txt.substr(0, semi) : txt;
        recordsTokens[dNum] = splitTokens(clean);
    }

    // Cache all Entity 128 (NURBS surfaces)
    std::unordered_map<int, NurbsSurface> surfaces;
    surfaces.reserve(256);

    for (const auto& [dNum, toks] : recordsTokens) {
        if (toks.empty() || toks[0] != "128") continue;
        if (toks.size() < 10) continue;

        NurbsSurface surf;
        surf.k1 = std::stoi(toks[1]);
        surf.k2 = std::stoi(toks[2]);
        surf.m1 = std::stoi(toks[3]);
        surf.m2 = std::stoi(toks[4]);

        int nKnotsU = surf.k1 + surf.m1 + 2;
        int nKnotsV = surf.k2 + surf.m2 + 2;
        int nCtrl   = (surf.k1 + 1) * (surf.k2 + 1);

        size_t minReq = 10 + nKnotsU + nKnotsV + nCtrl + nCtrl * 3;
        if (toks.size() < minReq) continue;

        surf.knotsU.resize(nKnotsU);
        for (int i = 0; i < nKnotsU; ++i) surf.knotsU[i] = parseIgesFloat(toks[10 + i]);

        surf.knotsV.resize(nKnotsV);
        for (int i = 0; i < nKnotsV; ++i) surf.knotsV[i] = parseIgesFloat(toks[10 + nKnotsU + i]);

        size_t wOff = 10 + nKnotsU + nKnotsV;
        surf.weights.resize(nCtrl);
        for (int i = 0; i < nCtrl; ++i) surf.weights[i] = parseIgesFloat(toks[wOff + i]);

        size_t ptOff = wOff + nCtrl;
        surf.ctrlPts.resize(nCtrl);
        for (int i = 0; i < nCtrl; ++i) {
            surf.ctrlPts[i].x = parseIgesFloat(toks[ptOff + i * 3]);
            surf.ctrlPts[i].y = parseIgesFloat(toks[ptOff + i * 3 + 1]);
            surf.ctrlPts[i].z = parseIgesFloat(toks[ptOff + i * 3 + 2]);
        }

        surfaces[dNum] = std::move(surf);
    }

    outMesh.clear();

    // Check for Entity 144 (Trimmed Surfaces)
    std::vector<std::pair<int, std::vector<std::string>>> entity144List;
    entity144List.reserve(surfaces.size());
    for (const auto& [dNum, toks] : recordsTokens) {
        if (!toks.empty() && toks[0] == "144") {
            entity144List.emplace_back(dNum, toks);
        }
    }

    if (!entity144List.empty()) {
        // Tessellate trimmed NURBS surfaces (Entity 144)
        for (const auto& [dNum, toks] : entity144List) {
            if (toks.size() < 5) continue;
            int surfD   = std::stoi(toks[1]);
            int nHoles  = std::stoi(toks[3]);
            int ptoD    = std::stoi(toks[4]);

            auto sIt = surfaces.find(surfD);
            if (sIt == surfaces.end()) continue;
            const auto& surf = sIt->second;

            // Resolve outer boundary (Entity 142)
            auto ptoIt = recordsTokens.find(ptoD);
            if (ptoIt == recordsTokens.end() || ptoIt->second.size() < 5) continue;
            int bptrOuter = std::stoi(ptoIt->second[4]);
            auto outerPoly = sampleCurve2D(bptrOuter, recordsTokens, 8);
            if (outerPoly.size() < 3) continue;

            // Resolve inner holes
            std::vector<std::vector<UVPoint>> holePolys;
            for (int h = 0; h < nHoles && (5 + h) < static_cast<int>(toks.size()); ++h) {
                int ptiD = std::stoi(toks[5 + h]);
                auto ptiIt = recordsTokens.find(ptiD);
                if (ptiIt != recordsTokens.end() && ptiIt->second.size() >= 5) {
                    int bptrHole = std::stoi(ptiIt->second[4]);
                    auto hPoly = sampleCurve2D(bptrHole, recordsTokens, 8);
                    if (hPoly.size() >= 3) {
                        holePolys.push_back(std::move(hPoly));
                    }
                }
            }

            // UV parameter bounds from outer polygon
            double uMin = outerPoly[0].u, uMax = outerPoly[0].u;
            double vMin = outerPoly[0].v, vMax = outerPoly[0].v;
            for (const auto& p : outerPoly) {
                uMin = std::min(uMin, p.u);
                uMax = std::max(uMax, p.u);
                vMin = std::min(vMin, p.v);
                vMax = std::max(vMax, p.v);
            }

            if (std::abs(uMax - uMin) < 1e-9 || std::abs(vMax - vMin) < 1e-9) continue;

            int nu = std::clamp((surf.k1 + 1) * 3, 6, 24);
            int nv = std::clamp((surf.k2 + 1) * 3, 6, 24);

            double du = (uMax - uMin) / nu;
            double dv = (vMax - vMin) / nv;

            std::vector<std::vector<core::Point3D>> gridPts(nu + 1, std::vector<core::Point3D>(nv + 1));
            for (int i = 0; i <= nu; ++i) {
                double u = uMin + i * du;
                for (int j = 0; j <= nv; ++j) {
                    double v = vMin + j * dv;
                    gridPts[i][j] = evalNurbsSurface(surf, u, v);
                }
            }

            for (int i = 0; i < nu; ++i) {
                for (int j = 0; j < nv; ++j) {
                    UVPoint centerPt{uMin + (i + 0.5) * du, vMin + (j + 0.5) * dv};

                    if (!pointInPolygon(centerPt, outerPoly)) continue;

                    bool inHole = false;
                    for (const auto& hPoly : holePolys) {
                        if (pointInPolygon(centerPt, hPoly)) {
                            inHole = true;
                            break;
                        }
                    }
                    if (inHole) continue;

                    const auto& p00 = gridPts[i][j];
                    const auto& p10 = gridPts[i + 1][j];
                    const auto& p11 = gridPts[i + 1][j + 1];
                    const auto& p01 = gridPts[i][j + 1];

                    outMesh.triangles.emplace_back(p00, p10, p11);
                    outMesh.triangles.emplace_back(p00, p11, p01);
                }
            }
        }
    } else {
        // Fallback: untrimmed Entity 128 surfaces
        for (const auto& [dNum, surf] : surfaces) {
            int nu = std::clamp((surf.k1 + 1) * 2, 4, 16);
            int nv = std::clamp((surf.k2 + 1) * 2, 4, 16);

            double uMin = surf.knotsU.front();
            double uMax = surf.knotsU.back();
            double vMin = surf.knotsV.front();
            double vMax = surf.knotsV.back();

            if (std::abs(uMax - uMin) < 1e-9 || std::abs(vMax - vMin) < 1e-9) continue;

            std::vector<std::vector<core::Point3D>> grid(nu, std::vector<core::Point3D>(nv));
            for (int i = 0; i < nu; ++i) {
                double fracU = std::clamp(static_cast<double>(i) / (nu - 1), 0.0, 1.0 - 1e-7);
                double u = uMin + (uMax - uMin) * fracU;
                for (int j = 0; j < nv; ++j) {
                    double fracV = std::clamp(static_cast<double>(j) / (nv - 1), 0.0, 1.0 - 1e-7);
                    double v = vMin + (vMax - vMin) * fracV;
                    grid[i][j] = evalNurbsSurface(surf, u, v);
                }
            }

            for (int i = 0; i < nu - 1; ++i) {
                for (int j = 0; j < nv - 1; ++j) {
                    const auto& p00 = grid[i][j];
                    const auto& p10 = grid[i + 1][j];
                    const auto& p11 = grid[i + 1][j + 1];
                    const auto& p01 = grid[i][j + 1];

                    outMesh.triangles.emplace_back(p00, p10, p11);
                    outMesh.triangles.emplace_back(p00, p11, p01);
                }
            }
        }
    }

    if (outMesh.empty()) {
        if (errorMsg) *errorMsg = "No tessellatable 3D NURBS surfaces found in IGES file.";
        return false;
    }

    return true;
}

} // namespace degmill::relief
