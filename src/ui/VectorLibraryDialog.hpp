// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QString>
#include <vector>

#include "core/AssetLibrary.hpp"
#include "core/Types.hpp"
#include "geometry/CadFileIO.hpp"

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace degmill::ui {

class VectorLibraryDialog : public QDialog {
    Q_OBJECT

public:
    explicit VectorLibraryDialog(
        const core::StockMaterial& stock,
        core::Unit fallbackUnit,
        const std::vector<core::Polyline>& canvasSelection,
        bool isLightTheme,
        QWidget* parent = nullptr
    );
    ~VectorLibraryDialog() override = default;

    void updateTheme(bool isLight);

    [[nodiscard]] int itemCount() const noexcept { return static_cast<int>(m_allItems.size()); }
    [[nodiscard]] bool insertIntoNewLayer() const noexcept;
    [[nodiscard]] QString selectedItemName() const;
    [[nodiscard]] std::vector<core::VectorLayer> layersToInsert() const;

private slots:
    void onCategoryChanged(QListWidgetItem* current);
    void onFilterChanged();
    void onGridSelectionChanged();
    void onUnitChanged();
    void onResetOriginalScale();
    void onFitToModel();
    void onNewFolderClicked();
    void onSaveSelectionClicked();
    void onRenameClicked();
    void onDeleteClicked();
    void onInsertClicked();

private:
    void setupUi();
    void reloadLibrary(const QString& selectFilePath = QString());
    void rebuildCategories();
    void rebuildGrid(const QString& selectFilePath = QString());
    void updateInspector();
    [[nodiscard]] const core::VectorLibraryItem* currentItem() const;

    core::StockMaterial m_stock;
    core::Unit m_fallbackUnit{core::Unit::Millimeters};
    std::vector<core::Polyline> m_canvasSelection;
    bool m_isLight{false};

    std::vector<core::VectorLibraryItem> m_allItems;
    std::vector<core::VectorLayer> m_currentLayers;
    double m_fitScaleMultiplier{1.0};
    double m_resultWidthMm{0.0};
    double m_resultHeightMm{0.0};

    QListWidget* m_catList{nullptr};
    QPushButton* m_btnNewFolder{nullptr};
    QLineEdit*   m_editSearch{nullptr};
    QComboBox*   m_comboSource{nullptr};
    QListWidget* m_gridList{nullptr};

    QLabel*      m_lblInspectorPreview{nullptr};
    QLabel*      m_lblSelName{nullptr};
    QLabel*      m_lblSelFmt{nullptr};
    QLabel*      m_lblSelDims{nullptr};
    QComboBox*   m_comboUnit{nullptr};
    QPushButton* m_btnOrigScale{nullptr};
    QPushButton* m_btnFitModel{nullptr};

    QButtonGroup* m_grpPlace{nullptr};
    QPushButton*  m_btnCenterModel{nullptr};
    QPushButton*  m_btnOrigin{nullptr};

    QButtonGroup* m_grpTargetLayer{nullptr};
    QPushButton*  m_btnActiveLayer{nullptr};
    QPushButton*  m_btnNewLayer{nullptr};

    QPushButton*  m_btnSaveSelection{nullptr};
    QPushButton*  m_btnRename{nullptr};
    QPushButton*  m_btnDelete{nullptr};

    QPushButton*  m_btnClose{nullptr};
    QPushButton*  m_btnInsert{nullptr};
};

} // namespace degmill::ui
