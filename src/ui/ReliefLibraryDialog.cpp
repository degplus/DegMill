// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/ReliefLibraryDialog.hpp"
#include "ui/UiTranslationHelpers.hpp"

#include <QApplication>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace degmill::ui {

namespace {

QString reliefLibraryStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#RelLibRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#RelLibTitleBar, QWidget#RelLibFooter, QWidget#RelLibToolbar { background-color: #F8FAFC; }"
            "QWidget#RelLibTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#RelLibToolbar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#RelLibFooter { border-top: 1px solid #E2E8F0; }"
            "QWidget#RelLibCats { background-color: #F8FAFC; border-right: 1px solid #E2E8F0; }"
            "QWidget#RelLibInspector, QScrollArea#RelLibInspectorScroll { background-color: #F8FAFC; }"
            "QScrollArea#RelLibInspectorScroll { border-left: 1px solid #E2E8F0; border-top: none; border-right: none; border-bottom: none; }"
            "QLabel#RelLibTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#RelLibBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
            "QLabel#RelLibMuted { color: #64748B; font-size: 11px; }"
            "QLabel#RelLibValue { color: #18181B; font-size: 11px; font-weight: 700; }"
            "QLabel#RelLibNote { color: #64748B; background-color: #FFFFFF; border: 1px solid #E2E8F0; "
            "  border-radius: 5px; padding: 6px 8px; font-size: 10.5px; }"
            "QLabel#RelLibPreviewBox { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 6px; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QListWidget#RelLibCatList { background-color: transparent; border: none; outline: none; }"
            "QListWidget#RelLibCatList::item { color: #64748B; border-radius: 5px; padding: 6px 9px; margin-bottom: 2px; font-size: 11px; font-weight: 600; }"
            "QListWidget#RelLibCatList::item:hover { background-color: #EEEEEE; color: #18181B; }"
            "QListWidget#RelLibCatList::item:selected { background-color: rgba(217, 119, 36, 0.14); color: #D97724; border: 1px solid rgba(217, 119, 36, 0.35); }"
            "QListWidget#RelLibGrid { background-color: #E2E8F0; border: none; padding: 10px; outline: none; }"
            "QListWidget#RelLibGrid::item { background-color: #FAFAFA; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  color: #18181B; padding: 6px; margin: 5px; font-size: 11px; font-weight: 600; }"
            "QListWidget#RelLibGrid::item:hover { border-color: #64748B; background-color: #FFFFFF; }"
            "QListWidget#RelLibGrid::item:selected { border: 2px solid #D97724; background-color: #FFFFFF; color: #18181B; }"
            "QLineEdit, QComboBox { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
            "QLineEdit:hover, QComboBox:hover { border-color: #64748B; }"
            "QLineEdit:focus, QComboBox:focus { border: 1px solid #D97724; }"
            "QLineEdit:disabled, QComboBox:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; selection-background-color: #EEEEEE; }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 6px 11px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#RelLibPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#RelLibPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QPushButton#RelLibPrimary:disabled { background-color: #E2E8F0; color: #94A3B8; border-color: #CBD5E1; }"
        );
    }

    return QStringLiteral(
        "QDialog#RelLibRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#RelLibTitleBar, QWidget#RelLibFooter, QWidget#RelLibToolbar { background-color: #141417; }"
        "QWidget#RelLibTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#RelLibToolbar { border-bottom: 1px solid #27272A; }"
        "QWidget#RelLibFooter { border-top: 1px solid #27272A; }"
        "QWidget#RelLibCats { background-color: #141417; border-right: 1px solid #27272A; }"
        "QWidget#RelLibInspector, QScrollArea#RelLibInspectorScroll { background-color: #141417; }"
        "QScrollArea#RelLibInspectorScroll { border-left: 1px solid #27272A; border-top: none; border-right: none; border-bottom: none; }"
        "QLabel#RelLibTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#RelLibBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
        "QLabel#RelLibMuted { color: #A1A1AA; font-size: 11px; }"
        "QLabel#RelLibValue { color: #E4E4E7; font-size: 11px; font-weight: 700; }"
        "QLabel#RelLibNote { color: #A1A1AA; background-color: #101013; border: 1px solid #27272A; "
        "  border-radius: 5px; padding: 6px 8px; font-size: 10.5px; }"
        "QLabel#RelLibPreviewBox { background-color: #101013; border: 1px solid #38383C; border-radius: 6px; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QListWidget#RelLibCatList { background-color: transparent; border: none; outline: none; }"
        "QListWidget#RelLibCatList::item { color: #A1A1AA; border-radius: 5px; padding: 6px 9px; margin-bottom: 2px; font-size: 11px; font-weight: 600; }"
        "QListWidget#RelLibCatList::item:hover { background-color: #2A2A2E; color: #E4E4E7; }"
        "QListWidget#RelLibCatList::item:selected { background-color: rgba(217, 119, 36, 0.16); color: #D97724; border: 1px solid rgba(217, 119, 36, 0.35); }"
        "QListWidget#RelLibGrid { background-color: #0B0B0D; border: none; padding: 10px; outline: none; }"
        "QListWidget#RelLibGrid::item { background-color: #18181B; border: 1px solid #38383C; border-radius: 6px; "
        "  color: #E4E4E7; padding: 6px; margin: 5px; font-size: 11px; font-weight: 600; }"
        "QListWidget#RelLibGrid::item:hover { border-color: #A1A1AA; background-color: #222226; }"
        "QListWidget#RelLibGrid::item:selected { border: 2px solid #D97724; background-color: #222226; color: #FFFFFF; }"
        "QLineEdit, QComboBox { background-color: #101013; color: #E4E4E7; border: 1px solid #2E2E33; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
        "QLineEdit:hover, QComboBox:hover { border-color: #A1A1AA; }"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid #D97724; }"
        "QLineEdit:disabled, QComboBox:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; selection-background-color: #2A2A2E; }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; border-radius: 5px; padding: 6px 11px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#RelLibPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#RelLibPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QPushButton#RelLibPrimary:disabled { background-color: #27272A; color: #52525B; border-color: #27272A; }"
    );
}

} // namespace

ReliefLibraryDialog::ReliefLibraryDialog(
    const relief::HeightfieldMatrix* activeReliefLayer,
    bool isLightTheme,
    QWidget* parent
)
    : QDialog(parent)
    , m_activeReliefLayer(activeReliefLayer)
    , m_hasActiveRelief(activeReliefLayer != nullptr && !activeReliefLayer->empty() && !activeReliefLayer->isZero())
    , m_isLight(isLightTheme)
{
    setObjectName(QStringLiteral("RelLibRoot"));
    setWindowTitle(tr("3D Library"));
    setModal(true);
    setMinimumSize(940, 650);
    resize(1080, 720);

    setupUi();
    updateTheme(m_isLight);
    reloadLibrary();
}

void ReliefLibraryDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Title bar
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("RelLibTitleBar"));
    auto* titleLay = new QHBoxLayout(titleBar);
    titleLay->setContentsMargins(16, 10, 16, 10);
    auto* lblTitle = new QLabel(tr("3D Library"), titleBar);
    lblTitle->setObjectName(QStringLiteral("RelLibTitle"));
    auto* badge = new QLabel(tr("3D RELIEFS"), titleBar);
    badge->setObjectName(QStringLiteral("RelLibBadge"));
    auto* sub = new QLabel(tr("Built-in .OBJ Relief Models + User 3D Library (.obj, .stl, .rlf)"), titleBar);
    sub->setObjectName(QStringLiteral("RelLibMuted"));
    titleLay->addWidget(lblTitle);
    titleLay->addWidget(badge);
    titleLay->addStretch(1);
    titleLay->addWidget(sub);
    root->addWidget(titleBar);

    // Body
    auto* body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    // Left: Categories
    auto* catPanel = new QWidget(this);
    catPanel->setObjectName(QStringLiteral("RelLibCats"));
    catPanel->setFixedWidth(220);
    auto* catLay = new QVBoxLayout(catPanel);
    catLay->setContentsMargins(10, 12, 10, 12);
    catLay->setSpacing(8);

    auto* catHead = new QLabel(tr("CATEGORIES"), catPanel);
    catHead->setObjectName(QStringLiteral("RelLibMuted"));
    m_catList = new QListWidget(catPanel);
    m_catList->setObjectName(QStringLiteral("RelLibCatList"));
    m_btnNewFolder = new QPushButton(tr("+ New User Folder..."), catPanel);
    catLay->addWidget(catHead);
    catLay->addWidget(m_catList, 1);
    catLay->addWidget(m_btnNewFolder);
    body->addWidget(catPanel);

    // Center: Search + Grid
    auto* centerPanel = new QWidget(this);
    auto* centerLay = new QVBoxLayout(centerPanel);
    centerLay->setContentsMargins(0, 0, 0, 0);
    centerLay->setSpacing(0);

    auto* toolbar = new QWidget(centerPanel);
    toolbar->setObjectName(QStringLiteral("RelLibToolbar"));
    auto* tbLay = new QHBoxLayout(toolbar);
    tbLay->setContentsMargins(12, 8, 12, 8);
    tbLay->setSpacing(8);
    m_editSearch = new QLineEdit(toolbar);
    m_editSearch->setPlaceholderText(tr("Search 3D models by name..."));
    m_comboFormat = new QComboBox(toolbar);
    m_comboFormat->setFixedWidth(145);
    m_comboFormat->addItem(tr("All Formats"), QString());
    m_comboFormat->addItem(tr("OBJ (*.obj)"), QStringLiteral("OBJ"));
    m_comboFormat->addItem(tr("STL (*.stl)"), QStringLiteral("STL"));
    m_comboFormat->addItem(tr("Legacy (*.rlf)"), QStringLiteral("RLF"));
    tbLay->addWidget(m_editSearch, 1);
    tbLay->addWidget(m_comboFormat);

    m_gridList = new QListWidget(centerPanel);
    m_gridList->setObjectName(QStringLiteral("RelLibGrid"));
    m_gridList->setViewMode(QListView::IconMode);
    m_gridList->setResizeMode(QListView::Adjust);
    m_gridList->setMovement(QListView::Static);
    m_gridList->setIconSize(QSize(116, 98));
    m_gridList->setGridSize(QSize(152, 144));
    m_gridList->setWordWrap(true);

    centerLay->addWidget(toolbar);
    centerLay->addWidget(m_gridList, 1);
    body->addWidget(centerPanel, 1);

    // Right: Inspector inside QScrollArea
    auto* inspScroll = new QScrollArea(this);
    inspScroll->setObjectName(QStringLiteral("RelLibInspectorScroll"));
    inspScroll->setWidgetResizable(true);
    inspScroll->setFrameShape(QFrame::NoFrame);
    inspScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inspScroll->setFixedWidth(326);

    auto* inspector = new QWidget(inspScroll);
    inspector->setObjectName(QStringLiteral("RelLibInspector"));
    auto* inspLay = new QVBoxLayout(inspector);
    inspLay->setContentsMargins(12, 12, 12, 12);
    inspLay->setSpacing(10);

    m_lblInspectorPreview = new QLabel(inspector);
    m_lblInspectorPreview->setObjectName(QStringLiteral("RelLibPreviewBox"));
    m_lblInspectorPreview->setFixedHeight(164);
    m_lblInspectorPreview->setAlignment(Qt::AlignCenter);
    inspLay->addWidget(m_lblInspectorPreview);

    auto* grpInfo = new QGroupBox(tr("3D MODEL DETAILS"), inspector);
    auto* infoLay = new QVBoxLayout(grpInfo);
    infoLay->setSpacing(7);

    auto* nameRow = new QHBoxLayout();
    m_lblSelName = new QLabel(tr("No Selection"), grpInfo);
    m_lblSelName->setObjectName(QStringLiteral("RelLibValue"));
    m_lblSelFmt = new QLabel(QStringLiteral("--"), grpInfo);
    m_lblSelFmt->setObjectName(QStringLiteral("RelLibBadge"));
    nameRow->addWidget(m_lblSelName, 1);
    nameRow->addWidget(m_lblSelFmt);

    auto* dimRow = new QHBoxLayout();
    auto* dimLbl = new QLabel(tr("Dimensions:"), grpInfo);
    dimLbl->setObjectName(QStringLiteral("RelLibMuted"));
    m_lblSelDims = new QLabel(QStringLiteral("--"), grpInfo);
    m_lblSelDims->setObjectName(QStringLiteral("RelLibValue"));
    dimRow->addWidget(dimLbl);
    dimRow->addStretch(1);
    dimRow->addWidget(m_lblSelDims);

    auto* triRow = new QHBoxLayout();
    auto* triLbl = new QLabel(tr("Triangles:"), grpInfo);
    triLbl->setObjectName(QStringLiteral("RelLibMuted"));
    m_lblSelTris = new QLabel(QStringLiteral("--"), grpInfo);
    m_lblSelTris->setObjectName(QStringLiteral("RelLibValue"));
    triRow->addWidget(triLbl);
    triRow->addStretch(1);
    triRow->addWidget(m_lblSelTris);

    auto* note = new QLabel(
        tr("Opening loads this mesh into Paste 3D Model for interactive 3D preview, sizing, and blend mode (zero-plane skipped)."),
        grpInfo
    );
    note->setObjectName(QStringLiteral("RelLibNote"));
    note->setWordWrap(true);

    infoLay->addLayout(nameRow);
    infoLay->addLayout(dimRow);
    infoLay->addLayout(triRow);
    infoLay->addWidget(note);
    inspLay->addWidget(grpInfo);

    auto* grpUser = new QGroupBox(tr("USER 3D LIBRARY"), inspector);
    auto* userLay = new QVBoxLayout(grpUser);
    userLay->setSpacing(6);
    m_btnSaveActive = new QPushButton(tr("Save Active Relief as .OBJ..."), grpUser);
    m_btnSaveActive->setEnabled(m_hasActiveRelief);
    auto* manageRow = new QHBoxLayout();
    manageRow->setSpacing(6);
    m_btnRename = new QPushButton(tr("Rename"), grpUser);
    m_btnDelete = new QPushButton(tr("Delete"), grpUser);
    manageRow->addWidget(m_btnRename, 1);
    manageRow->addWidget(m_btnDelete, 1);
    userLay->addWidget(m_btnSaveActive);
    userLay->addLayout(manageRow);
    inspLay->addWidget(grpUser);
    inspLay->addStretch(1);

    inspScroll->setWidget(inspector);
    body->addWidget(inspScroll);
    root->addLayout(body, 1);

    // Footer
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("RelLibFooter"));
    auto* footLay = new QHBoxLayout(footer);
    footLay->setContentsMargins(16, 10, 16, 10);
    auto* pathLbl = new QLabel(
        tr("User folder: %1").arg(core::AssetLibrary::userReliefLibraryDir()),
        footer
    );
    pathLbl->setObjectName(QStringLiteral("RelLibMuted"));
    m_btnClose = new QPushButton(tr("Close"), footer);
    m_btnOpenPaste = new QPushButton(tr("Open in Paste 3D Model..."), footer);
    m_btnOpenPaste->setObjectName(QStringLiteral("RelLibPrimary"));
    m_btnOpenPaste->setDefault(true);

    footLay->addWidget(pathLbl, 1);
    footLay->addWidget(m_btnClose);
    footLay->addWidget(m_btnOpenPaste);
    root->addWidget(footer);

    connect(m_catList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur, QListWidgetItem*) {
        onCategoryChanged(cur);
    });
    connect(m_editSearch, &QLineEdit::textChanged, this, &ReliefLibraryDialog::onFilterChanged);
    connect(m_comboFormat, &QComboBox::currentIndexChanged, this, &ReliefLibraryDialog::onFilterChanged);
    connect(m_gridList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem*, QListWidgetItem*) {
        onGridSelectionChanged();
    });
    connect(m_gridList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
        onOpenPasteClicked();
    });
    connect(m_btnNewFolder, &QPushButton::clicked, this, &ReliefLibraryDialog::onNewFolderClicked);
    connect(m_btnSaveActive, &QPushButton::clicked, this, &ReliefLibraryDialog::onSaveActiveReliefClicked);
    connect(m_btnRename, &QPushButton::clicked, this, &ReliefLibraryDialog::onRenameClicked);
    connect(m_btnDelete, &QPushButton::clicked, this, &ReliefLibraryDialog::onDeleteClicked);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnOpenPaste, &QPushButton::clicked, this, &ReliefLibraryDialog::onOpenPasteClicked);
}

void ReliefLibraryDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(reliefLibraryStyleSheet(isLight));
}

void ReliefLibraryDialog::reloadLibrary(const QString& selectFilePath) {
    m_allItems = core::AssetLibrary::scanReliefLibrary();
    rebuildCategories();
    rebuildGrid(selectFilePath);
}

void ReliefLibraryDialog::rebuildCategories() {
    const QString prevCat = m_catList->currentItem()
        ? m_catList->currentItem()->data(Qt::UserRole).toString()
        : QString();

    m_catList->blockSignals(true);
    m_catList->clear();

    auto* allItem = new QListWidgetItem(
        tr("All 3D Models (%1)").arg(m_allItems.size()),
        m_catList
    );
    allItem->setData(Qt::UserRole, QString());

    const QStringList cats = core::AssetLibrary::listReliefCategories();
    for (const QString& c : cats) {
        int count = 0;
        for (const auto& it : m_allItems) {
            if (it.category.compare(c, Qt::CaseInsensitive) == 0) count++;
        }
        auto* ci = new QListWidgetItem(QStringLiteral("%1 (%2)").arg(translatedLibraryCategory(c)).arg(count), m_catList);
        ci->setData(Qt::UserRole, c);
    }

    int targetRow = 0;
    if (!prevCat.isEmpty()) {
        for (int i = 0; i < m_catList->count(); ++i) {
            if (m_catList->item(i)->data(Qt::UserRole).toString().compare(prevCat, Qt::CaseInsensitive) == 0) {
                targetRow = i;
                break;
            }
        }
    }
    m_catList->setCurrentRow(targetRow);
    m_catList->blockSignals(false);
}

void ReliefLibraryDialog::rebuildGrid(const QString& selectFilePath) {
    const QString selectedCat = m_catList->currentItem()
        ? m_catList->currentItem()->data(Qt::UserRole).toString()
        : QString();
    const QString query = m_editSearch->text().trimmed();
    const QString fmtFilter = m_comboFormat->currentData().toString();

    m_gridList->blockSignals(true);
    m_gridList->clear();

    int selectRow = -1;
    for (size_t i = 0; i < m_allItems.size(); ++i) {
        const auto& item = m_allItems[i];
        if (!selectedCat.isEmpty() && item.category.compare(selectedCat, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!fmtFilter.isEmpty() && item.format.compare(fmtFilter, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!query.isEmpty() && !item.name.contains(query, Qt::CaseInsensitive)) {
            continue;
        }

        const QPixmap thumb = core::AssetLibrary::cachedReliefThumbnail(item, nullptr, QSize(116, 98));
        const QString label = QStringLiteral("%1\n%2 x %3 x %4 mm")
            .arg(item.name)
            .arg(item.widthMm, 0, 'f', 0)
            .arg(item.heightMm, 0, 'f', 0)
            .arg(item.depthMm, 0, 'f', 1);

        auto* gi = new QListWidgetItem(QIcon(thumb), label, m_gridList);
        gi->setData(Qt::UserRole, static_cast<int>(i));
        gi->setToolTip(tr("%1 (%2)\n%3").arg(item.name, item.format, translatedLibraryCategory(item.category)));

        if (!selectFilePath.isEmpty() && item.filePath == selectFilePath) {
            selectRow = m_gridList->count() - 1;
        }
    }

    if (m_gridList->count() > 0) {
        m_gridList->setCurrentRow(selectRow >= 0 ? selectRow : 0);
    }
    m_gridList->blockSignals(false);
    onGridSelectionChanged();
}

const core::ReliefLibraryItem* ReliefLibraryDialog::currentItem() const {
    auto* cur = m_gridList->currentItem();
    if (!cur) return nullptr;
    const int idx = cur->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= static_cast<int>(m_allItems.size())) return nullptr;
    return &m_allItems[static_cast<size_t>(idx)];
}

void ReliefLibraryDialog::onCategoryChanged(QListWidgetItem*) {
    rebuildGrid();
}

void ReliefLibraryDialog::onFilterChanged() {
    rebuildGrid(currentItem() ? currentItem()->filePath : QString());
}

void ReliefLibraryDialog::onGridSelectionChanged() {
    updateInspector();
}

void ReliefLibraryDialog::updateInspector() {
    m_selectedMesh.clear();
    const auto* item = currentItem();
    if (!item) {
        m_lblInspectorPreview->setPixmap(QPixmap());
        m_lblSelName->setText(tr("No Selection"));
        m_lblSelFmt->setText(QStringLiteral("--"));
        m_lblSelDims->setText(QStringLiteral("--"));
        m_lblSelTris->setText(QStringLiteral("--"));
        m_btnRename->setEnabled(false);
        m_btnDelete->setEnabled(false);
        m_btnOpenPaste->setEnabled(false);
        return;
    }

    // Read only cached thumbnail and metadata here so switching tabs/items stays instantaneous
    const QPixmap bigThumb = core::AssetLibrary::cachedReliefThumbnail(*item, nullptr, QSize(160, 160));
    m_lblInspectorPreview->setPixmap(bigThumb);
    m_lblSelName->setText(item->name);
    m_lblSelFmt->setText(item->format);
    m_lblSelDims->setText(tr("%1 x %2 x %3 mm")
        .arg(item->widthMm, 0, 'f', 1)
        .arg(item->heightMm, 0, 'f', 1)
        .arg(item->depthMm, 0, 'f', 1));
    m_lblSelTris->setText(QString::number(item->triangleCount));

    m_btnRename->setEnabled(!item->isBuiltIn);
    m_btnDelete->setEnabled(!item->isBuiltIn);
    m_btnOpenPaste->setEnabled(item->triangleCount > 0);
}

void ReliefLibraryDialog::onNewFolderClicked() {
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        tr("New User 3D Folder"),
        tr("Folder name:"),
        QLineEdit::Normal,
        QString(),
        &ok
    ).trimmed();
    if (!ok || name.isEmpty()) return;
    if (!core::AssetLibrary::createUserReliefCategory(name)) {
        QMessageBox::warning(this, tr("New User 3D Folder"), tr("Invalid folder name."));
        return;
    }
    reloadLibrary();
}

void ReliefLibraryDialog::onSaveActiveReliefClicked() {
    if (!m_hasActiveRelief || !m_activeReliefLayer) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        tr("Save Active Relief to 3D Library"),
        tr("3D model name:"),
        QLineEdit::Normal,
        tr("Custom Relief"),
        &ok
    ).trimmed();
    if (!ok || name.isEmpty()) return;

    QString cat = QStringLiteral("User 3D Library");
    if (m_catList->currentItem()) {
        const QString c = m_catList->currentItem()->data(Qt::UserRole).toString();
        if (!c.isEmpty()) cat = c;
    }

    const QString savedPath = core::AssetLibrary::saveActiveReliefToLibrary(*m_activeReliefLayer, cat, name);
    if (savedPath.isEmpty()) {
        QMessageBox::critical(this, tr("Save Active Relief"), tr("Failed to export active relief as .OBJ."));
        return;
    }
    reloadLibrary(savedPath);
}

void ReliefLibraryDialog::onRenameClicked() {
    const auto* item = currentItem();
    if (!item || item->isBuiltIn) return;
    bool ok = false;
    const QString newName = QInputDialog::getText(
        this,
        tr("Rename 3D Library Model"),
        tr("New name:"),
        QLineEdit::Normal,
        item->name,
        &ok
    ).trimmed();
    if (!ok || newName.isEmpty() || newName == item->name) return;
    if (!core::AssetLibrary::renameUserReliefItem(item->filePath, newName)) {
        QMessageBox::warning(this, tr("Rename"), tr("Could not rename item (name may already exist)."));
        return;
    }
    reloadLibrary();
}

void ReliefLibraryDialog::onDeleteClicked() {
    const auto* item = currentItem();
    if (!item || item->isBuiltIn) return;
    const auto res = QMessageBox::question(
        this,
        tr("Delete 3D Library Model"),
        tr("Permanently delete '%1' from your User 3D Library?").arg(item->name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (res != QMessageBox::Yes) return;
    core::AssetLibrary::deleteUserReliefItem(item->filePath);
    reloadLibrary();
}

void ReliefLibraryDialog::onOpenPasteClicked() {
    const auto* item = currentItem();
    if (!item) return;

    if (m_selectedMesh.empty()) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        std::string err;
        const bool ok = core::AssetLibrary::loadReliefMesh(*item, m_selectedMesh, &err);
        QApplication::restoreOverrideCursor();
        if (!ok || m_selectedMesh.empty()) {
            QMessageBox::critical(
                this,
                tr("3D Library"),
                tr("Failed to load 3D mesh '%1':\n%2")
                    .arg(item->name, QString::fromStdString(err))
            );
            return;
        }
    }
    accept();
}

QString ReliefLibraryDialog::selectedItemName() const {
    const auto* item = currentItem();
    return item ? item->name : tr("3D Library Model");
}

} // namespace degmill::ui
