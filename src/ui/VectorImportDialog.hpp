// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QString>
#include <vector>

#include "core/Types.hpp"
#include "geometry/CadFileIO.hpp"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace degmill::ui {

enum class VectorImportPlacement {
    CenterInModel = 0,
    AtOrigin = 1,
    KeepOriginal = 2
};

class VectorImportPreviewWidget;

class VectorImportDialog : public QDialog {
    Q_OBJECT

public:
    explicit VectorImportDialog(
        const QString& filePath,
        const core::StockMaterial& stock,
        core::Unit fallbackUnit,
        bool isLightTheme,
        bool hasOpenModel = true,
        QWidget* parent = nullptr
    );
    ~VectorImportDialog() override = default;

    void updateTheme(bool isLight);

    [[nodiscard]] const geometry::VectorImportMetadata& metadata() const noexcept { return m_meta; }
    [[nodiscard]] geometry::VectorImportUnitMode selectedUnitMode() const noexcept;
    [[nodiscard]] VectorImportPlacement placement() const noexcept;
    [[nodiscard]] bool keepFileLayers() const noexcept;
    [[nodiscard]] double currentScaleFactor() const noexcept { return m_fitScaleMultiplier; }
    [[nodiscard]] double resultWidthMm() const noexcept { return m_resultWidthMm; }
    [[nodiscard]] double resultHeightMm() const noexcept { return m_resultHeightMm; }
    [[nodiscard]] std::vector<core::VectorLayer> importedLayers() const;

private slots:
    void onOptionsChanged();
    void onResetOriginalScale();
    void onFitToModel();

private:
    void setupUi();
    void reloadVectorPreview();

    QString m_filePath;
    core::StockMaterial m_stock;
    core::Unit m_fallbackUnit{core::Unit::Millimeters};
    bool m_isLight{false};
    bool m_hasOpenModel{true};
    geometry::VectorImportMetadata m_meta;

    std::vector<core::VectorLayer> m_previewLayers;
    double m_fitScaleMultiplier{1.0};
    double m_resultWidthMm{0.0};
    double m_resultHeightMm{0.0};

    QLabel* m_lblTitle{nullptr};
    QLabel* m_lblDetectedBadge{nullptr};
    VectorImportPreviewWidget* m_previewWidget{nullptr};
    QLabel* m_lblHudCounts{nullptr};
    QLabel* m_lblHudIgnored{nullptr};
    QLabel* m_lblHudSize{nullptr};

    QLabel* m_lblScalePill{nullptr};
    QComboBox* m_comboUnit{nullptr};
    QLabel* m_lblWidthVal{nullptr};
    QLabel* m_lblHeightVal{nullptr};
    QPushButton* m_btnOrigScale{nullptr};
    QPushButton* m_btnFitModel{nullptr};

    QButtonGroup* m_grpPlacement{nullptr};
    QPushButton* m_btnPlaceCenter{nullptr};
    QPushButton* m_btnPlaceOrigin{nullptr};
    QPushButton* m_btnPlaceFile{nullptr};

    QButtonGroup* m_grpLayers{nullptr};
    QPushButton* m_btnKeepLayers{nullptr};
    QPushButton* m_btnActiveLayer{nullptr};
    QCheckBox* m_chkJoinSegments{nullptr};

    QPushButton* m_btnCancel{nullptr};
    QPushButton* m_btnImport{nullptr};
};

} // namespace degmill::ui
