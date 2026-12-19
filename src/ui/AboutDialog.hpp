// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QTabWidget;
class QTextBrowser;
class QPushButton;

namespace degmill::ui {

class AboutDialog : public QDialog {
    Q_OBJECT

public:
    explicit AboutDialog(bool isLight, QWidget* parent = nullptr, const QString& openGlSummary = QString());
    ~AboutDialog() override = default;

    void updateTheme(bool isLight);
    [[nodiscard]] QString gplLicenseText() const;
    [[nodiscard]] QString licensesText() const;
    [[nodiscard]] int currentTabIndex() const;

private slots:
    void onCopySystemInfo();

private:
    void setupUi();
    void updateBrandLinksHtml();
    void applyCardTheme();

    bool m_isLight{false};
    QString m_openGlSummary;
    QTabWidget* m_tabs{nullptr};
    QLabel* m_logoLabel{nullptr};
    QLabel* m_taglineLabel{nullptr};
    QLabel* m_versionLabel{nullptr};
    QLabel* m_licenseSummaryLabel{nullptr};
    QLabel* m_brandInfoLabel{nullptr};
    QTextBrowser* m_gplBrowser{nullptr};
    QTextBrowser* m_licensesBrowser{nullptr};
    QPushButton* m_btnCopySysInfo{nullptr};
    QPushButton* m_btnClose{nullptr};
};

} // namespace degmill::ui
