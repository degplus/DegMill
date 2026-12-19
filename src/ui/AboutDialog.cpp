// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "AboutDialog.hpp"
#include "core/BrandInfo.hpp"
#include "core/SupportLinks.hpp"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

namespace degmill::ui {

namespace {

QWidget* makeSectionCard(const QString& titleText, QWidget* parent, QVBoxLayout*& outBodyLayout) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("AssistantCard"));

    auto* cardLay = new QVBoxLayout(card);
    cardLay->setContentsMargins(14, 12, 14, 12);
    cardLay->setSpacing(8);

    auto* titleLbl = new QLabel(titleText, card);
    titleLbl->setObjectName(QStringLiteral("CardHeaderLabel"));
    cardLay->addWidget(titleLbl);

    outBodyLayout = new QVBoxLayout();
    outBodyLayout->setContentsMargins(0, 2, 0, 0);
    outBodyLayout->setSpacing(5);
    cardLay->addLayout(outBodyLayout);

    return card;
}

} // namespace

AboutDialog::AboutDialog(bool isLight, QWidget* parent, const QString& openGlSummary)
    : QDialog(parent), m_isLight(isLight), m_openGlSummary(openGlSummary) {
    setWindowTitle(tr("About DegMill"));
    setMinimumSize(600, 500);
    resize(630, 535);
    setupUi();
    updateTheme(m_isLight);
}

void AboutDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    m_tabs = new QTabWidget(this);
    root->addWidget(m_tabs, 1);

    // --- Tab 1: About ---
    auto* aboutPage = new QWidget(m_tabs);
    auto* aboutLay = new QVBoxLayout(aboutPage);
    aboutLay->setContentsMargins(10, 12, 10, 10);
    aboutLay->setSpacing(10);

    auto* heroCard = new QFrame(aboutPage);
    heroCard->setObjectName(QStringLiteral("AssistantCard"));
    auto* heroLay = new QHBoxLayout(heroCard);
    heroLay->setContentsMargins(14, 14, 14, 14);
    heroLay->setSpacing(12);

    auto* brandCol = new QVBoxLayout();
    brandCol->setSpacing(4);
    m_logoLabel = new QLabel(heroCard);
    brandCol->addWidget(m_logoLabel);

    m_taglineLabel = new QLabel(
        tr("Artistic 2.5D/3D CAD/CAM — 2D Vector CAD, 3D Heightfield Relief & CNC CAM"),
        heroCard);
    m_taglineLabel->setObjectName(QStringLiteral("MutedMetaLabel"));
    m_taglineLabel->setWordWrap(true);
    brandCol->addWidget(m_taglineLabel);
    heroLay->addLayout(brandCol, 1);

    m_versionLabel = new QLabel(
        tr("v%1").arg(QString::fromLatin1(core::BrandInfo::kVersion)),
        heroCard);
    m_versionLabel->setObjectName(QStringLiteral("VersionPill"));
    m_versionLabel->setAlignment(Qt::AlignCenter);
    heroLay->addWidget(m_versionLabel, 0, Qt::AlignTop);
    aboutLay->addWidget(heroCard);

    QVBoxLayout* licBody = nullptr;
    auto* licCard = makeSectionCard(tr("LICENSE & DISTRIBUTION"), aboutPage, licBody);
    m_licenseSummaryLabel = new QLabel(
        tr("<b>Copyright (C) 2026 DegPlus</b><br>"
           "<b>GNU General Public License v3.0 or later (GPL-3.0-or-later)</b> — Free and open-source "
           "software for personal, educational, hobby, and commercial use. See the <b>GNU GPL v3</b> tab "
           "or the accompanying <code>LICENSE</code> file for full terms.<br>"
           "<b>CNC Safety Notice:</b> Provided AS IS without warranty (GPL v3 Sections 15 &amp; 16). Always verify "
           "toolpaths, feeds, spindle speeds, and Safe Z clearances before machining."),
        licCard);
    m_licenseSummaryLabel->setWordWrap(true);
    m_licenseSummaryLabel->setObjectName(QStringLiteral("CardBodyLabel"));
    licBody->addWidget(m_licenseSummaryLabel);
    aboutLay->addWidget(licCard);

    QVBoxLayout* infoBody = nullptr;
    auto* infoCard = makeSectionCard(tr("PROJECT & SUPPORT"), aboutPage, infoBody);
    m_brandInfoLabel = new QLabel(infoCard);
    m_brandInfoLabel->setWordWrap(true);
    m_brandInfoLabel->setTextFormat(Qt::RichText);
    m_brandInfoLabel->setOpenExternalLinks(true);
    m_brandInfoLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
    m_brandInfoLabel->setObjectName(QStringLiteral("CardBodyLabel"));
    infoBody->addWidget(m_brandInfoLabel);
    aboutLay->addWidget(infoCard);

    aboutLay->addStretch();
    m_tabs->addTab(aboutPage, tr("About"));

    // --- Tab 2: GNU GPL v3 License ---
    auto* gplPage = new QWidget(m_tabs);
    auto* gplPageLay = new QVBoxLayout(gplPage);
    gplPageLay->setContentsMargins(10, 12, 10, 10);
    gplPageLay->setSpacing(10);

    QVBoxLayout* gplBody = nullptr;
    auto* gplCard = makeSectionCard(tr("GNU GENERAL PUBLIC LICENSE — VERSION 3"), gplPage, gplBody);
    m_gplBrowser = new QTextBrowser(gplCard);
    m_gplBrowser->setOpenExternalLinks(false);
    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    monoFont.setPointSize(9);
    m_gplBrowser->setFont(monoFont);

    QString gplText;
    for (const QString& candidate : {
             QStringLiteral(":/legal/LICENSE"),
             QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("LICENSE")),
             QStringLiteral("LICENSE")}) {
        QFile f(candidate);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            gplText = QString::fromUtf8(f.readAll());
            break;
        }
    }
    if (gplText.isEmpty()) {
        gplText = tr("GNU General Public License v3.0 or later (GPL-3.0-or-later).\n"
                     "Full license text is distributed in the accompanying LICENSE file "
                     "or at https://www.gnu.org/licenses/gpl-3.0.txt.");
    }
    m_gplBrowser->setPlainText(gplText);
    gplBody->addWidget(m_gplBrowser, 1);
    gplPageLay->addWidget(gplCard, 1);
    m_tabs->addTab(gplPage, tr("GNU GPL v3"));

    // --- Tab 3: Third-Party Licenses ---
    auto* licPage = new QWidget(m_tabs);
    auto* licPageLay = new QVBoxLayout(licPage);
    licPageLay->setContentsMargins(10, 12, 10, 10);
    licPageLay->setSpacing(10);

    QVBoxLayout* thirdBody = nullptr;
    auto* thirdCard = makeSectionCard(tr("THIRD-PARTY COMPONENTS & ATTRIBUTIONS"), licPage, thirdBody);
    m_licensesBrowser = new QTextBrowser(thirdCard);
    m_licensesBrowser->setOpenExternalLinks(false);
    const QStringList licItems = {
        tr("<b>Qt 6</b> (Core, Gui, Widgets, OpenGLWidgets, PrintSupport, Svg) — GNU Lesser General Public License v3.0 (LGPL-3.0), dynamically linked."),
        tr("<b>OpenCASCADE Technology (OCCT)</b> — GNU Lesser General Public License v2.1 (LGPL-2.1) with OCCT Exception, dynamically linked."),
        tr("<b>FreeType</b> — FreeType License (FTL) / GNU GPL v2+. Portions of this software are copyright &copy; The FreeType Project (www.freetype.org)."),
        tr("<b>Clipper2</b> — Boost Software License 1.0 (BSL-1.0)."),
        tr("<b>Boost (Boost.Polygon)</b> — Boost Software License 1.0 (BSL-1.0)."),
        tr("<b>miniz</b> — MIT License."),
        tr("<b>nlohmann/json</b> — MIT License."),
        tr("<b>SQLite3</b> — Public Domain."),
        tr("<b>zlib</b> — zlib License."),
        tr("<b>OpenMP / Compiler Runtime</b> — GCC Runtime Library Exception v3.1 (Linux/macOS) and Microsoft Visual C++ Redistributable (Windows)."),
        tr("<b>Hershey Vector Fonts (1967)</b> — Originally created by Dr. A. V. Hershey (U.S. National Bureau of Standards); "
           "coordinate format by James Hurt (Cognition, Inc.); SVG adaptation by Marty McGuire &amp; Windell H. Oskay.")
    };
    QString licHtml;
    for (const QString& item : licItems) {
        licHtml += QStringLiteral("<p>%1</p>").arg(item);
    }
    m_licensesBrowser->setHtml(licHtml);
    thirdBody->addWidget(m_licensesBrowser, 1);
    licPageLay->addWidget(thirdCard, 1);
    m_tabs->addTab(licPage, tr("Third-Party Licenses"));

    // Footer buttons
    auto* btnRow = new QHBoxLayout();
    m_btnCopySysInfo = new QPushButton(tr("Copy System Info"), this);
    m_btnCopySysInfo->setObjectName(QStringLiteral("SecondaryButton"));
    m_btnCopySysInfo->setToolTip(tr("Copy version, OS, Qt, and OpenGL details for bug reports"));
    connect(m_btnCopySysInfo, &QPushButton::clicked, this, &AboutDialog::onCopySystemInfo);
    btnRow->addWidget(m_btnCopySysInfo);
    btnRow->addStretch();

    m_btnClose = new QPushButton(tr("Close"), this);
    m_btnClose->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnClose->setDefault(true);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::accept);
    btnRow->addWidget(m_btnClose);
    root->addLayout(btnRow);
}

void AboutDialog::updateBrandLinksHtml() {
    if (!m_brandInfoLabel) return;

    const QString authorStr = QString::fromUtf8(core::BrandInfo::kAuthorName).trimmed();
    const QString websiteStr = QString::fromUtf8(core::BrandInfo::kWebsiteUrl).trimmed();
    const QString repoStr = QString::fromUtf8(core::BrandInfo::kRepositoryUrl).trimmed();
    const QString supportStr = QString::fromUtf8(core::BrandInfo::kSupportUrl).trimmed();
    const QString issuesStr = QString::fromUtf8(core::BrandInfo::kIssuesUrl).trimmed();
    const QString linkColor = m_isLight ? QStringLiteral("#B45309") : QStringLiteral("#F59E0B");

    auto makeAnchor = [&linkColor](const QString& url, const QString& label) {
        const QString escapedUrl = url.toHtmlEscaped();
        const QString escapedLabel = label.isEmpty() ? escapedUrl : label.toHtmlEscaped();
        return QStringLiteral("<a href='%1' style='color:%2; text-decoration:underline;'>%3</a>")
            .arg(escapedUrl, linkColor, escapedLabel);
    };

    QString infoHtml = tr("<p style='margin:2px 0;'><b>Author / Maintainer:</b> %1</p>")
        .arg(authorStr.isEmpty() ? tr("DegPlus") : authorStr.toHtmlEscaped());
    if (!websiteStr.isEmpty()) {
        infoHtml += tr("<p style='margin:2px 0;'><b>Website &amp; Releases:</b> %1</p>")
            .arg(makeAnchor(websiteStr, websiteStr));
    }
    if (!repoStr.isEmpty()) {
        infoHtml += tr("<p style='margin:2px 0;'><b>Source Code (GPL v3+):</b> %1</p>")
            .arg(makeAnchor(repoStr, repoStr));
    }
    if (!supportStr.isEmpty()) {
        infoHtml += tr("<p style='margin:2px 0;'><b>Voluntary Support:</b> %1</p>")
            .arg(makeAnchor(supportStr, supportStr));
    }
    if (!issuesStr.isEmpty()) {
        infoHtml += tr("<p style='margin:2px 0;'><b>Bug Tracker:</b> %1</p>")
            .arg(makeAnchor(issuesStr, tr("Report an Issue on GitHub")));
    }
    m_brandInfoLabel->setText(infoHtml);
}

void AboutDialog::onCopySystemInfo() {
    if (QClipboard* clipboard = QApplication::clipboard()) {
        clipboard->setText(core::systemInfoText(m_openGlSummary));
    }
    if (m_btnCopySysInfo) {
        m_btnCopySysInfo->setText(tr("Copied!"));
        QPointer<QPushButton> btn(m_btnCopySysInfo);
        QTimer::singleShot(1800, this, [btn]() {
            if (btn) {
                btn->setText(tr("Copy System Info"));
            }
        });
    }
}

void AboutDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (m_logoLabel) {
        const QString logoPath = isLight
            ? QStringLiteral(":/branding/degmill_logo_light_transp.png")
            : QStringLiteral(":/branding/degmill_logo_dark_transp.png");
        QPixmap pix(logoPath);
        if (!pix.isNull()) {
            m_logoLabel->setPixmap(pix.scaledToHeight(46, Qt::SmoothTransformation));
        } else {
            m_logoLabel->setText(tr("<b>DegMill</b>"));
        }
    }
    updateBrandLinksHtml();
    applyCardTheme();
}

void AboutDialog::applyCardTheme() {
    if (m_isLight) {
        setStyleSheet(QStringLiteral(
            "QDialog { background-color: #F4F4F6; color: #18181B; }"
            "QTabWidget::pane { background-color: #F4F4F6; border: 1px solid #CBD5E1; border-radius: 6px; }"
            "QTabBar::tab { background-color: #E2E8F0; color: #52525B; padding: 7px 14px; border: 1px solid #CBD5E1; border-bottom: none; border-top-left-radius: 5px; border-top-right-radius: 5px; margin-right: 4px; font-weight: 600; font-size: 12px; }"
            "QTabBar::tab:hover { background-color: #CBD5E1; color: #18181B; }"
            "QTabBar::tab:selected { background-color: #FFFFFF; color: #18181B; border-bottom: 2px solid #D97724; }"
            "#AssistantCard { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 6px; }"
            "#CardHeaderLabel { color: #18181B; font-size: 11px; font-weight: bold; border-left: 3px solid #D97724; padding-left: 7px; background: transparent; }"
            "#CardBodyLabel { color: #334155; font-size: 12px; background: transparent; }"
            "#MutedMetaLabel { color: #52525B; font-size: 11.5px; background: transparent; }"
            "#VersionPill { background-color: #FFF7ED; color: #B45309; border: 1px solid #D97724; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: bold; }"
            "QTextBrowser { background-color: #FAFAFA; color: #1E293B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 8px; font-size: 12px; }"
            "QTextBrowser:focus { border-color: #D97724; }"
            "#SecondaryButton { background-color: #FFFFFF; color: #334155; border: 1px solid #CBD5E1; border-radius: 5px; padding: 7px 14px; font-size: 12px; font-weight: 600; }"
            "#SecondaryButton:hover { background-color: #F1F5F9; border-color: #D97724; color: #18181B; }"
            "#SecondaryButton:pressed { background-color: #E2E8F0; }"
            "#SecondaryButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #CBD5E1; }"
            "#PrimaryButton { background-color: #D97724; color: #FFFFFF; border: 1px solid #B45309; border-radius: 5px; padding: 7px 20px; font-size: 12px; font-weight: bold; }"
            "#PrimaryButton:hover { background-color: #B45309; }"
            "#PrimaryButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #CBD5E1; }"
        ));
    } else {
        setStyleSheet(QStringLiteral(
            "QDialog { background-color: #141416; color: #E4E4E7; }"
            "QTabWidget::pane { background-color: #141416; border: 1px solid #38383C; border-radius: 6px; }"
            "QTabBar::tab { background-color: #1F1F23; color: #A1A1AA; padding: 7px 14px; border: 1px solid #38383C; border-bottom: none; border-top-left-radius: 5px; border-top-right-radius: 5px; margin-right: 4px; font-weight: 600; font-size: 12px; }"
            "QTabBar::tab:hover { background-color: #27272A; color: #FFFFFF; }"
            "QTabBar::tab:selected { background-color: #18181B; color: #E4E4E7; border-bottom: 2px solid #D97724; }"
            "#AssistantCard { background-color: #18181B; border: 1px solid #38383C; border-radius: 6px; }"
            "#CardHeaderLabel { color: #E4E4E7; font-size: 11px; font-weight: bold; border-left: 3px solid #D97724; padding-left: 7px; background: transparent; }"
            "#CardBodyLabel { color: #D4D4D8; font-size: 12px; background: transparent; }"
            "#MutedMetaLabel { color: #A1A1AA; font-size: 11.5px; background: transparent; }"
            "#VersionPill { background-color: #2A1D12; color: #F59E0B; border: 1px solid #D97724; border-radius: 10px; padding: 3px 10px; font-size: 11px; font-weight: bold; }"
            "QTextBrowser { background-color: #141416; color: #D4D4D8; border: 1px solid #38383C; border-radius: 5px; padding: 8px; font-size: 12px; }"
            "QTextBrowser:focus { border-color: #D97724; }"
            "#SecondaryButton { background-color: #1F1F23; color: #D4D4D8; border: 1px solid #38383C; border-radius: 5px; padding: 7px 14px; font-size: 12px; font-weight: 600; }"
            "#SecondaryButton:hover { background-color: #27272A; border-color: #D97724; color: #FFFFFF; }"
            "#SecondaryButton:pressed { background-color: #18181B; }"
            "#SecondaryButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
            "#PrimaryButton { background-color: #D97724; color: #FFFFFF; border: 1px solid #F59E0B; border-radius: 5px; padding: 7px 20px; font-size: 12px; font-weight: bold; }"
            "#PrimaryButton:hover { background-color: #EA8C38; }"
            "#PrimaryButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        ));
    }
}

QString AboutDialog::gplLicenseText() const {
    return m_gplBrowser ? m_gplBrowser->toPlainText() : QString();
}

QString AboutDialog::licensesText() const {
    return m_licensesBrowser ? m_licensesBrowser->toPlainText() : QString();
}

int AboutDialog::currentTabIndex() const {
    return m_tabs ? m_tabs->currentIndex() : -1;
}

} // namespace degmill::ui
