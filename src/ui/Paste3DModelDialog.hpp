// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QGroupBox>
#include <string>
#include "core/Types.hpp"
#include "core/AppSettings.hpp"
#include "relief/MeshProjector.hpp"

namespace degmill::ui {

enum class ModelRefZ {
    Bottom = 0, // Z = 0 on model bottom
    Center = 1, // Z = 0 on model center
    Top    = 2  // Z = 0 on model top
};

class Paste3DModelDialog : public QDialog {
    Q_OBJECT

public:
    explicit Paste3DModelDialog(
        QWidget* parent,
        const core::StockMaterial& stock,
        const relief::Mesh3D& mesh,
        const std::string& modelName = "3D Model"
    );
    ~Paste3DModelDialog() override = default;

    [[nodiscard]] relief::Mesh3D transformedMesh() const;
    [[nodiscard]] relief::ProjectionCombineMode combineMode() const;
    [[nodiscard]] std::string modelName() const { return m_modelName; }
    void setStockMaterial(const core::StockMaterial& stock);
    [[nodiscard]] const core::StockMaterial& stockMaterial() const noexcept { return m_stock; }

signals:
    void previewMeshUpdated(const relief::Mesh3D& previewMesh);
    void pasteRequested(const relief::Mesh3D& mesh, relief::ProjectionCombineMode mode);
    void dialogClosed();

protected:
    void closeEvent(QCloseEvent* event) override;

public slots:
    void onApplyClicked();
    void onOrientFlatClicked();
    void onRotateStep(char axis, double deltaDeg);
    void onMetersToMmClicked();
    void onFitToMaterialClicked();

private slots:
    void onPositionChanged();
    void onRotationChanged();
    void onSizeMmChanged();
    void onScalePercentChanged();
    void onCenterInModelClicked();
    void onBaseAnchorChanged(int id);
    void onPasteClicked();
    void onCloseClicked();

private:
    void setupUi();
    void updateDisplayUnits();
    void recomputeTransform(bool fromMm, int axis = 0);
    void updateSpinBoxes();
    void updateCurrentSizeLabels();

    core::StockMaterial     m_stock;
    relief::Mesh3D          m_originalMesh;
    relief::BoundingBox3D   m_origBbox;
    std::string             m_modelName;
    core::Unit              m_displayUnit{core::Unit::Millimeters};
    bool                    m_updating{false};
    int                     m_selectedAnchor{4}; // 0:TL, 1:TR, 2:BL, 3:BR, 4:Center

    // Position controls
    QPushButton*    m_btnCenterModel{nullptr};
    QButtonGroup*   m_anchorGroup{nullptr};
    QRadioButton*   m_radBaseAnchor[5]{nullptr}; // 0:TL, 1:TR, 2:BL, 3:BR, 4:Center
    QWidget*        m_anchorDiagramWidget{nullptr};

    QDoubleSpinBox* m_spinPosX{nullptr};
    QDoubleSpinBox* m_spinPosY{nullptr};
    QDoubleSpinBox* m_spinPosZ{nullptr};
    QLabel*         m_lblCurrentSizeX{nullptr};
    QLabel*         m_lblCurrentSizeY{nullptr};
    QLabel*         m_lblCurrentSizeZ{nullptr};

    // Rotation and mirror controls (3 columns X, Y, Z)
    QPushButton*    m_btnOrientFlat{nullptr};
    QDoubleSpinBox* m_spinRotX{nullptr};
    QDoubleSpinBox* m_spinRotY{nullptr};
    QDoubleSpinBox* m_spinRotZ{nullptr};
    QCheckBox*      m_chkMirrorX{nullptr};
    QCheckBox*      m_chkMirrorY{nullptr};
    QCheckBox*      m_chkMirrorZ{nullptr};

    // Size and scale controls (3 columns X, Y, Z)
    QPushButton*    m_btnMetersToMm{nullptr};
    QPushButton*    m_btnFitMaterial{nullptr};
    QCheckBox*      m_chkLinkX{nullptr};
    QCheckBox*      m_chkLinkY{nullptr};
    QCheckBox*      m_chkLinkZ{nullptr};
    QDoubleSpinBox* m_spinSizeX{nullptr};
    QDoubleSpinBox* m_spinSizeY{nullptr};
    QDoubleSpinBox* m_spinSizeZ{nullptr};
    QDoubleSpinBox* m_spinScaleX{nullptr};
    QDoubleSpinBox* m_spinScaleY{nullptr};
    QDoubleSpinBox* m_spinScaleZ{nullptr};

    // Combine mode
    QComboBox*      m_comboCombineMode{nullptr};

    // Action buttons
    QPushButton*    m_btnApply{nullptr};
    QPushButton*    m_btnPaste{nullptr};
    QPushButton*    m_btnClose{nullptr};
};

} // namespace degmill::ui
