// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

namespace degmill::core {

struct BrandInfo {
    static constexpr const char* kAppName = "DegMill";
    static constexpr const char* kDesktopId = "degmill";
    static constexpr const char* kVersion = "1.0.0";
    static constexpr const char* kTagline = "Artistic 2.5D/3D CAD/CAM";
    static constexpr const char* kOrgName = "";
    static constexpr const char* kLicenseSummary =
        "GNU General Public License v3.0 or later (GPL-3.0-or-later) — "
        "Free and open-source software; provided AS IS without warranty.";

    // Centralized identity & official public URLs
    static constexpr const char* kAuthorName = "DegPlus";
    static constexpr const char* kWebsiteUrl = "https://degplus.github.io/DegMill/";
    static constexpr const char* kSupportUrl = "https://degplus.github.io/DegMill/support.html";
    static constexpr const char* kManualBaseUrl = "https://degplus.github.io/DegMill/manual/";
    static constexpr const char* kIssuesUrl = "https://github.com/degplus/DegMill/issues/new";
    static constexpr const char* kRepositoryUrl = "https://github.com/degplus/DegMill";
};

} // namespace degmill::core
