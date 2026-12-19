// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QGroupBox>
#include <QString>
#include "io/LegacyArtReader.hpp"

namespace degmill::ui {

enum class LegacyArtImportMode {
    FullProjectOpen,
    VectorImportOnly,
    ReliefImportOnly
};

class LegacyArtImportDialog : public QDialog {
    Q_OBJECT

public:
    explicit LegacyArtImportDialog(
        QWidget* parent,
        const QString& filePath,
        const io::LegacyArtModelInfo& info,
        LegacyArtImportMode mode = LegacyArtImportMode::FullProjectOpen
    );
    ~LegacyArtImportDialog() override = default;

    [[nodiscard]] bool importModelSetup() const;
    [[nodiscard]] bool importVectors() const;
    [[nodiscard]] bool importRelief() const;
    [[nodiscard]] bool importToolpaths() const;

    [[nodiscard]] static bool isAssistantEnabled();
    static void setAssistantEnabled(bool enabled);

private slots:
    void onOpenAllClicked();
    void onOpenSelectedClicked();

private:
    void setupUi();

    QString m_filePath;
    io::LegacyArtModelInfo m_info;
    LegacyArtImportMode m_mode;

    QCheckBox* m_chkModelSetup{nullptr};
    QCheckBox* m_chkVectors{nullptr};
    QCheckBox* m_chkRelief{nullptr};
    QCheckBox* m_chkToolpaths{nullptr};
    QCheckBox* m_chkAlwaysShow{nullptr};

    bool m_selectedModelSetup{true};
    bool m_selectedVectors{true};
    bool m_selectedRelief{false};
    bool m_selectedToolpaths{false};
};

} // namespace degmill::ui
