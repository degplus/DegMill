// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QString>
#include <vector>

#include "core/AssetLibrary.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/MeshProjector.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace degmill::ui {

class ReliefLibraryDialog : public QDialog {
    Q_OBJECT

public:
    explicit ReliefLibraryDialog(
        const relief::HeightfieldMatrix* activeReliefLayer,
        bool isLightTheme,
        QWidget* parent = nullptr
    );
    ~ReliefLibraryDialog() override = default;

    void updateTheme(bool isLight);

    [[nodiscard]] int itemCount() const noexcept { return static_cast<int>(m_allItems.size()); }
    [[nodiscard]] const relief::Mesh3D& selectedMesh() const noexcept { return m_selectedMesh; }
    [[nodiscard]] QString selectedItemName() const;

private slots:
    void onCategoryChanged(QListWidgetItem* current);
    void onFilterChanged();
    void onGridSelectionChanged();
    void onNewFolderClicked();
    void onSaveActiveReliefClicked();
    void onRenameClicked();
    void onDeleteClicked();
    void onOpenPasteClicked();

private:
    void setupUi();
    void reloadLibrary(const QString& selectFilePath = QString());
    void rebuildCategories();
    void rebuildGrid(const QString& selectFilePath = QString());
    void updateInspector();
    [[nodiscard]] const core::ReliefLibraryItem* currentItem() const;

    const relief::HeightfieldMatrix* m_activeReliefLayer{nullptr};
    bool m_hasActiveRelief{false};
    bool m_isLight{false};

    std::vector<core::ReliefLibraryItem> m_allItems;
    relief::Mesh3D m_selectedMesh;

    QListWidget* m_catList{nullptr};
    QPushButton* m_btnNewFolder{nullptr};
    QLineEdit*   m_editSearch{nullptr};
    QComboBox*   m_comboFormat{nullptr};
    QListWidget* m_gridList{nullptr};

    QLabel*      m_lblInspectorPreview{nullptr};
    QLabel*      m_lblSelName{nullptr};
    QLabel*      m_lblSelFmt{nullptr};
    QLabel*      m_lblSelDims{nullptr};
    QLabel*      m_lblSelTris{nullptr};

    QPushButton* m_btnSaveActive{nullptr};
    QPushButton* m_btnRename{nullptr};
    QPushButton* m_btnDelete{nullptr};

    QPushButton* m_btnClose{nullptr};
    QPushButton* m_btnOpenPaste{nullptr};
};

} // namespace degmill::ui
