// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QImage>
#include <vector>

#include "core/ProjectDocument.hpp"
#include "ui/SheetPrintEngine.hpp"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QWidget;

namespace degmill::ui {

enum class PrintDefaultAction {
    Print = 0,
    ExportPdf = 1
};

class SheetPreviewWidget;

class PrintOptionsDialog : public QDialog {
    Q_OBJECT

public:
    explicit PrintOptionsDialog(
        const core::ProjectDocument& document,
        const QImage& snapshot3D,
        bool isLightTheme,
        PrintDefaultAction defaultAction = PrintDefaultAction::Print,
        QWidget* parent = nullptr
    );
    ~PrintOptionsDialog() override = default;

    void updateTheme(bool isLight);
    [[nodiscard]] PrintSheetOptions currentOptions() const;
    [[nodiscard]] int pageCount() const noexcept { return static_cast<int>(m_pages.size()); }
    [[nodiscard]] int currentPageIndex() const noexcept { return m_currentPage; }
    void setCurrentPageIndex(int index);

private slots:
    void onOptionsChanged();
    void onPrintClicked();
    void onExportPdfClicked();

private:
    void setupUi();
    void loadInitialOptions();
    void syncSubGroupStates();
    void rebuildPreview();
    void rebuildPagerBar();

    const core::ProjectDocument& m_document;
    QImage m_snapshot3D;
    bool m_isLight{false};
    PrintDefaultAction m_defaultAction{PrintDefaultAction::Print};

    std::vector<PrintPageSpec> m_pages;
    int m_currentPage{0};

    // Header badge
    QLabel* m_lblBadge{nullptr};

    // Card 1: Content
    QCheckBox* m_chk2DVectors{nullptr};
    QWidget*   m_grp2DSub{nullptr};
    QButtonGroup* m_grpColorMode{nullptr};
    QPushButton*  m_btnColorBw{nullptr};
    QPushButton*  m_btnColorLayer{nullptr};
    QCheckBox* m_chkStockOrigin{nullptr};
    QCheckBox* m_chkBitmaps{nullptr};

    QCheckBox* m_chk2DToolpaths{nullptr};
    QWidget*   m_grpTpSub{nullptr};
    QCheckBox* m_chkTpLegend{nullptr};

    QCheckBox* m_chk3DSnapshot{nullptr};

    QCheckBox* m_chkSummary{nullptr};
    QWidget*   m_grpSummarySub{nullptr};
    QCheckBox* m_chkClientMode{nullptr};

    // Card 2: Scale & Layout
    QButtonGroup* m_grpScaleMode{nullptr};
    QPushButton*  m_btnScaleFit{nullptr};
    QPushButton*  m_btnScaleReal{nullptr};

    QWidget*      m_boxComposition{nullptr};
    QButtonGroup* m_grpComposition{nullptr};
    QPushButton*  m_btnCompSingle{nullptr};
    QPushButton*  m_btnCompSeparate{nullptr};

    QWidget*      m_boxTileOpts{nullptr};
    QButtonGroup* m_grpOverlap{nullptr};
    QPushButton*  m_btnOv0{nullptr};
    QPushButton*  m_btnOv5{nullptr};
    QPushButton*  m_btnOv10{nullptr};
    QCheckBox*    m_chkCropMarks{nullptr};

    // Card 3: Page Setup
    QComboBox*    m_comboPaper{nullptr};
    QButtonGroup* m_grpOrient{nullptr};
    QPushButton*  m_btnLand{nullptr};
    QPushButton*  m_btnPort{nullptr};
    QComboBox*    m_comboMargin{nullptr};

    // Card 4: Metadata & Notes
    QLineEdit*      m_editTitle{nullptr};
    QLineEdit*      m_editClient{nullptr};
    QPlainTextEdit* m_editNotes{nullptr};

    // Right Preview
    QLabel*             m_chipPaper{nullptr};
    QLabel*             m_chipScale{nullptr};
    QWidget*            m_pagerContainer{nullptr};
    QHBoxLayout*        m_pagerLayout{nullptr};
    SheetPreviewWidget* m_previewWidget{nullptr};

    // Footer Buttons
    QPushButton* m_btnCancel{nullptr};
    QPushButton* m_btnPrint{nullptr};
    QPushButton* m_btnExportPdf{nullptr};
};

} // namespace degmill::ui
