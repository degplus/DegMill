// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <nlohmann/json.hpp>
#include <string>

namespace degmill::ui {

struct WorkspaceLayoutData {
    int version{1};
    QString mainWindowGeometryBase64;
    QString workspaceSplitterStateBase64;
    QString leftSplitterStateBase64;
    int savedAssistantWidth{260};
    int savedToolpathWidth{300};
    int savedRightWidth{280};
    QStringList leftTabsOrder{QStringLiteral("Assistant"), QStringLiteral("Tool Settings"), QStringLiteral("Toolpaths")};
    QStringList rightTabsOrder{QStringLiteral("Vector Layers"), QStringLiteral("Relief Layers")};
    int viewLayout{0}; // 0 = Tabbed, 1 = SideBySide
    bool isLightTheme{false};

    [[nodiscard]] nlohmann::json toJson() const {
        nlohmann::json j;
        j["version"] = version;
        j["mainWindowGeometry"] = mainWindowGeometryBase64.toStdString();
        j["workspaceSplitterState"] = workspaceSplitterStateBase64.toStdString();
        j["leftSplitterState"] = leftSplitterStateBase64.toStdString();
        j["savedAssistantWidth"] = savedAssistantWidth;
        j["savedToolpathWidth"] = savedToolpathWidth;
        j["savedRightWidth"] = savedRightWidth;

        nlohmann::json leftArr = nlohmann::json::array();
        for (const auto& s : leftTabsOrder) {
            leftArr.push_back(s.toStdString());
        }
        j["leftTabsOrder"] = leftArr;

        nlohmann::json rightArr = nlohmann::json::array();
        for (const auto& s : rightTabsOrder) {
            rightArr.push_back(s.toStdString());
        }
        j["rightTabsOrder"] = rightArr;

        j["viewLayout"] = viewLayout;
        j["isLightTheme"] = isLightTheme;
        return j;
    }

    static bool fromJson(const nlohmann::json& j, WorkspaceLayoutData& out) {
        if (!j.is_object()) return false;
        WorkspaceLayoutData d;
        d.version = j.value("version", 1);
        d.mainWindowGeometryBase64 = QString::fromStdString(j.value("mainWindowGeometry", std::string{}));
        d.workspaceSplitterStateBase64 = QString::fromStdString(j.value("workspaceSplitterState", std::string{}));
        d.leftSplitterStateBase64 = QString::fromStdString(j.value("leftSplitterState", std::string{}));
        d.savedAssistantWidth = std::max(120, j.value("savedAssistantWidth", 260));
        d.savedToolpathWidth = std::max(150, j.value("savedToolpathWidth", 300));
        d.savedRightWidth = std::max(140, j.value("savedRightWidth", 280));

        if (j.contains("leftTabsOrder") && j["leftTabsOrder"].is_array()) {
            d.leftTabsOrder.clear();
            for (const auto& item : j["leftTabsOrder"]) {
                if (item.is_string()) {
                    d.leftTabsOrder << QString::fromStdString(item.get<std::string>());
                }
            }
        }
        if (j.contains("rightTabsOrder") && j["rightTabsOrder"].is_array()) {
            d.rightTabsOrder.clear();
            for (const auto& item : j["rightTabsOrder"]) {
                if (item.is_string()) {
                    d.rightTabsOrder << QString::fromStdString(item.get<std::string>());
                }
            }
        }

        d.viewLayout = j.value("viewLayout", 0);
        if (d.viewLayout < 0 || d.viewLayout > 1) d.viewLayout = 0;
        d.isLightTheme = j.value("isLightTheme", false);
        out = std::move(d);
        return true;
    }
};

} // namespace degmill::ui
