// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/BrandInfo.hpp"

#include <QString>
#include <QSysInfo>
#include <QUrl>
#include <QUrlQuery>
#include <QtGlobal>

namespace degmill::core {

/// Maps an application language code (e.g. "pt_BR", "es_ES", "en_US") to the
/// localized online manual URL (`?lang=en|pt|es`).
[[nodiscard]] inline QUrl manualUrlForLanguage(const QString& languageCode) {
    QString lang = QStringLiteral("en");
    if (languageCode.startsWith(QStringLiteral("pt"), Qt::CaseInsensitive)) {
        lang = QStringLiteral("pt");
    } else if (languageCode.startsWith(QStringLiteral("es"), Qt::CaseInsensitive)) {
        lang = QStringLiteral("es");
    }

    QUrl url(QString::fromLatin1(BrandInfo::kManualBaseUrl));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("lang"), lang);
    url.setQuery(query);
    return url;
}

/// Builds a concise, privacy-safe technical environment summary for bug reports
/// and clipboard copy actions (no personal paths, usernames, or telemetry).
[[nodiscard]] inline QString systemInfoText(const QString& openGlSummary = QString()) {
    QStringList lines;
    lines << QStringLiteral("Application: %1 v%2")
                 .arg(QString::fromLatin1(BrandInfo::kAppName),
                      QString::fromLatin1(BrandInfo::kVersion));
    lines << QStringLiteral("OS: %1 (%2)")
                 .arg(QSysInfo::prettyProductName(),
                      QSysInfo::currentCpuArchitecture());
    lines << QStringLiteral("Qt: %1").arg(QString::fromLatin1(qVersion()));
    const QString gl = openGlSummary.trimmed();
    if (!gl.isEmpty()) {
        lines << QStringLiteral("OpenGL: %1").arg(gl);
    }
    return lines.join(QLatin1Char('\n'));
}

/// Builds a transparent GitHub Issue URL targeting the YAML bug report template
/// with pre-filled environment details. Nothing is transmitted automatically;
/// the user reviews and submits in browser.
[[nodiscard]] inline QUrl bugReportUrl(const QString& openGlSummary = QString()) {
    QUrl url(QString::fromLatin1(BrandInfo::kIssuesUrl));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("template"), QStringLiteral("bug_report.yml"));
    query.addQueryItem(QStringLiteral("title"), QStringLiteral("[Bug] "));
    query.addQueryItem(QStringLiteral("environment"), systemInfoText(openGlSummary));
    url.setQuery(query);
    return url;
}

} // namespace degmill::core
