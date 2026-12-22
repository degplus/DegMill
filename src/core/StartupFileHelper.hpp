// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QCoreApplication>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace degmill::core {

/// Returns true if the given file path has a project or vector extension that
/// DegMill can open directly from a shell/desktop launch (.deg, .art, .dxf, .svg).
[[nodiscard]] inline bool isSupportedStartupFileExtension(const QString& filePath) {
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    return suffix == QLatin1String("deg")
        || suffix == QLatin1String("art")
        || suffix == QLatin1String("dxf")
        || suffix == QLatin1String("svg");
}

/// Validates and canonicalizes a single file path or file:// URL passed from the
/// OS shell, Finder, or command line. Returns an empty string on empty or invalid input.
[[nodiscard]] inline QString resolveStartupProjectPath(const QString& rawArg, QString* outError = nullptr) {
    if (outError) outError->clear();

    QString candidate = rawArg.trimmed();
    if (candidate.isEmpty()) {
        return {};
    }

    if (candidate.startsWith(QLatin1String("file://"), Qt::CaseInsensitive)) {
        const QUrl url(candidate);
        if (url.isLocalFile()) {
            candidate = url.toLocalFile();
        }
    }

    const QFileInfo info(candidate);
    if (!info.exists()) {
        if (outError) {
            *outError = QCoreApplication::translate("main", "File does not exist: %1").arg(candidate);
        }
        return {};
    }
    if (!info.isFile()) {
        if (outError) {
            *outError = QCoreApplication::translate("main", "Expected a project file, not a directory: %1").arg(candidate);
        }
        return {};
    }
    if (!isSupportedStartupFileExtension(info.fileName())) {
        if (outError) {
            *outError = QCoreApplication::translate(
                "main",
                "Unsupported file format \"%1\". Supported formats: .deg, .art, .dxf, .svg.")
                .arg(info.fileName());
        }
        return {};
    }

    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

/// Resolves the first non-empty positional argument from a shell/CLI invocation.
[[nodiscard]] inline QString resolveStartupProjectPath(const QStringList& positionalArgs, QString* outError = nullptr) {
    for (const QString& arg : positionalArgs) {
        if (!arg.trimmed().isEmpty()) {
            return resolveStartupProjectPath(arg, outError);
        }
    }
    if (outError) outError->clear();
    return {};
}

} // namespace degmill::core
