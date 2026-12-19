// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SaveToolpathsDialog.hpp"
#include "ThemeIcon.hpp"
#include "core/AppSettings.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QPushButton>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QMessageBox>
#include <QHeaderView>
#include <QSettings>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QApplication>

namespace degmill::ui {

SaveToolpathsDialog::SaveToolpathsDialog(
    const std::vector<cam::Toolpath>& availableToolpaths,
    const core::StockMaterial& stock,
    int preSelectedToolpathId,
    const QString& defaultProgramName,
    QWidget* parent
) : QDialog(parent),
    m_allToolpaths(availableToolpaths),
    m_stock(stock),
    m_preSelectedId(preSelectedToolpathId),
    m_programName(defaultProgramName.isEmpty() ? QStringLiteral("DEGMILL_JOB") : defaultProgramName)
{
    if (qApp) {
        m_isLight = (qApp->palette().color(QPalette::Window).value() > 128);
    }
    setWindowFlags(Qt::Window);
    setWindowTitle(tr("Save Toolpaths"));
    resize(900, 600);
    setMinimumSize(820, 540);

    m_postConfigs = postp::PostProcessor::getAvailablePresets();

    // Scan for custom .degpost presets in postp/
    auto scanPostpDir = [this](const QString& dirPath) {
        QDir dir(dirPath);
        if (dir.exists()) {
            const QStringList filters{QStringLiteral("*.degpost")};
            const auto files = dir.entryInfoList(filters, QDir::Files | QDir::Readable);
            for (const auto& fi : files) {
                postp::PostProcessor p;
                if (p.loadFromDegPost(fi.absoluteFilePath().toStdString())) {
                    bool alreadyExists = std::any_of(m_postConfigs.begin(), m_postConfigs.end(), [&](const postp::PostConfig& c) {
                        return c.name == p.config().name;
                    });
                    if (!alreadyExists) {
                        m_postConfigs.push_back(p.config());
                    }
                }
            }
        }
    };
    scanPostpDir(QStringLiteral("postp"));
    scanPostpDir(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("postp")));
    scanPostpDir(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../Resources/postp")));

    setupUI();
    loadSettings();
    populateAvailableList();
}

void SaveToolpathsDialog::setupUI() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    // =======================================================================
    // Top Section: Two list boxes with transfer & reorder controls
    // =======================================================================
    auto* topListsLayout = new QHBoxLayout();
    topListsLayout->setSpacing(8);

    // Left List: Toolpaths Available
    auto* leftContainer = new QVBoxLayout();
    leftContainer->setSpacing(4);
    auto* lblAvailable = new QLabel(tr("Toolpaths:"), this);
    lblAvailable->setStyleSheet(QStringLiteral("font-weight: bold;"));
    leftContainer->addWidget(lblAvailable);

    m_treeAvailable = new QTreeWidget(this);
    m_treeAvailable->setHeaderLabels({tr("T No."), tr("Toolpath Name"), tr("Tool Description")});
    m_treeAvailable->setRootIsDecorated(false);
    m_treeAvailable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_treeAvailable->setSortingEnabled(true);
    m_treeAvailable->header()->setSectionsClickable(true);
    m_treeAvailable->header()->setSortIndicatorShown(true);
    m_treeAvailable->header()->resizeSection(0, 55);
    m_treeAvailable->header()->resizeSection(1, 140);
    leftContainer->addWidget(m_treeAvailable);
    topListsLayout->addLayout(leftContainer, 1);

    // Center Transfer Buttons
    auto* transferBtnLayout = new QVBoxLayout();
    transferBtnLayout->setSpacing(6);
    transferBtnLayout->addStretch(1);

    m_btnMoveRight = new QPushButton(this);
    m_btnMoveRight->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-right.svg"), m_isLight));
    m_btnMoveRight->setToolTip(tr("Add selected toolpath to save queue"));
    m_btnMoveRight->setFixedSize(36, 32);

    m_btnMoveLeft = new QPushButton(this);
    m_btnMoveLeft->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-left.svg"), m_isLight));
    m_btnMoveLeft->setToolTip(tr("Remove selected toolpath from save queue"));
    m_btnMoveLeft->setFixedSize(36, 32);

    m_btnMoveAllLeft = new QPushButton(QStringLiteral("<<"), this);
    m_btnMoveAllLeft->setToolTip(tr("Remove all toolpaths from save queue"));
    m_btnMoveAllLeft->setFixedSize(36, 32);
    m_btnMoveAllLeft->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 13px;"));

    transferBtnLayout->addWidget(m_btnMoveRight);
    transferBtnLayout->addWidget(m_btnMoveLeft);
    transferBtnLayout->addWidget(m_btnMoveAllLeft);
    transferBtnLayout->addStretch(1);
    topListsLayout->addLayout(transferBtnLayout);

    // Right List: Toolpaths to Save
    auto* rightContainer = new QVBoxLayout();
    rightContainer->setSpacing(4);
    auto* lblToSave = new QLabel(tr("Toolpaths to save:"), this);
    lblToSave->setStyleSheet(QStringLiteral("font-weight: bold;"));
    rightContainer->addWidget(lblToSave);

    m_treeToSave = new QTreeWidget(this);
    m_treeToSave->setHeaderLabels({tr("T No."), tr("Toolpath Name"), tr("Tool Description")});
    m_treeToSave->setRootIsDecorated(false);
    m_treeToSave->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_treeToSave->setSortingEnabled(true);
    m_treeToSave->header()->setSectionsClickable(true);
    m_treeToSave->header()->setSortIndicatorShown(true);
    m_treeToSave->header()->resizeSection(0, 55);
    m_treeToSave->header()->resizeSection(1, 140);
    rightContainer->addWidget(m_treeToSave);
    topListsLayout->addLayout(rightContainer, 1);

    // Reorder Buttons (beside right list)
    auto* reorderBtnLayout = new QVBoxLayout();
    reorderBtnLayout->setSpacing(6);
    reorderBtnLayout->addStretch(1);

    m_btnMoveUp = new QPushButton(this);
    m_btnMoveUp->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-up.svg"), m_isLight));
    m_btnMoveUp->setToolTip(tr("Move toolpath up in cutting sequence"));
    m_btnMoveUp->setFixedSize(36, 32);

    m_btnMoveDown = new QPushButton(this);
    m_btnMoveDown->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-down.svg"), m_isLight));
    m_btnMoveDown->setToolTip(tr("Move toolpath down in cutting sequence"));
    m_btnMoveDown->setFixedSize(36, 32);

    reorderBtnLayout->addWidget(m_btnMoveUp);
    reorderBtnLayout->addWidget(m_btnMoveDown);
    reorderBtnLayout->addStretch(1);
    topListsLayout->addLayout(reorderBtnLayout);

    mainLayout->addLayout(topListsLayout, 1);

    // =======================================================================
    // Bottom Section: Options (Left) and Output Configuration (Right)
    // =======================================================================
    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(12);

    auto* leftControlsLayout = new QVBoxLayout();
    leftControlsLayout->setSpacing(8);

    // GroupBox: Save Options (Left-aligned options)
    auto* grpOptions = new QGroupBox(tr("Save Options"), this);
    auto* optionsLayout = new QVBoxLayout(grpOptions);
    optionsLayout->setSpacing(6);

    m_chkSeparateFiles = new QCheckBox(tr("Save toolpaths to separate files"), this);
    m_chkAppendDetails = new QCheckBox(tr("Append toolpath details to file name"), this);
    m_chkAddHomeMove = new QCheckBox(tr("Add home move at end of file"), this);
    m_chkAddHomeMove->setChecked(true);

    m_btnSpoolDir = new QPushButton(tr("Change Spool Directory..."), this);
    m_btnSpoolDir->setToolTip(tr("Select target directory for saved toolpath files"));

    optionsLayout->addWidget(m_chkSeparateFiles);
    optionsLayout->addWidget(m_chkAppendDetails);
    optionsLayout->addWidget(m_chkAddHomeMove);
    optionsLayout->addWidget(m_btnSpoolDir);
    leftControlsLayout->addWidget(grpOptions);

    // GroupBox: Machine Controls (Air/Flood/Dwell/Pause)
    auto* grpMachine = new QGroupBox(tr("Machine Controls"), this);
    auto* machLayout = new QVBoxLayout(grpMachine);
    machLayout->setSpacing(6);

    m_chkMistCoolant = new QCheckBox(tr("Enable Air / Mist (M7)"), this);
    m_chkFloodCoolant = new QCheckBox(tr("Enable Flood Coolant (M8)"), this);

    auto* dwellLayout = new QHBoxLayout();
    dwellLayout->setSpacing(6);
    m_chkSpindleDwell = new QCheckBox(tr("Spindle Start Dwell (G4):"), this);
    m_spnDwellSeconds = new QDoubleSpinBox(this);
    m_spnDwellSeconds->setRange(0.1, 60.0);
    m_spnDwellSeconds->setValue(5.0);
    m_spnDwellSeconds->setSingleStep(0.5);
    m_spnDwellSeconds->setDecimals(1);
    m_spnDwellSeconds->setSuffix(QStringLiteral(" s"));
    m_spnDwellSeconds->setEnabled(false);
    dwellLayout->addWidget(m_chkSpindleDwell);
    dwellLayout->addWidget(m_spnDwellSeconds);
    dwellLayout->addStretch(1);

    m_chkToolChangePause = new QCheckBox(tr("Pause on Tool Change (M0)"), this);
    m_chkConstantVelocity = new QCheckBox(tr("Constant Velocity (G64)"), this);
    m_chkConstantVelocity->setToolTip(tr(
        "Emit G64 Constant Velocity path-blending mode in program header for smooth 3D feeds.\n"
        "Automatically disabled for GRBL controllers that do not support G64."));

    machLayout->addWidget(m_chkMistCoolant);
    machLayout->addWidget(m_chkFloodCoolant);
    machLayout->addLayout(dwellLayout);
    machLayout->addWidget(m_chkToolChangePause);
    machLayout->addWidget(m_chkConstantVelocity);
    leftControlsLayout->addWidget(grpMachine);

    bottomLayout->addLayout(leftControlsLayout, 1);

    // Right Layout: File Path & Post Processor Settings
    auto* rightSettingsLayout = new QVBoxLayout();
    rightSettingsLayout->setSpacing(8);

    auto* gridSettings = new QGridLayout();
    gridSettings->setSpacing(8);

    // Save In row
    auto* lblSaveIn = new QLabel(tr("Save in:"), this);
    m_txtSaveDir = new QLineEdit(this);
    m_txtSaveDir->setReadOnly(true);
    gridSettings->addWidget(lblSaveIn, 0, 0);
    gridSettings->addWidget(m_txtSaveDir, 0, 1, 1, 2);

    // File Name row
    auto* lblFileName = new QLabel(tr("File name:"), this);
    m_cmbFileName = new QComboBox(this);
    m_cmbFileName->setEditable(true);
    m_cmbFileName->setInsertPolicy(QComboBox::NoInsert);
    m_btnBrowse = new QPushButton(this);
    m_btnBrowse->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/doc-open.svg"), m_isLight));
    m_btnBrowse->setIconSize(QSize(18, 18));
    m_btnBrowse->setToolTip(tr("Browse Output File / Location..."));
    m_btnBrowse->setFixedSize(32, 28);
    m_btnBrowse->setStyleSheet(QStringLiteral("padding: 2px;"));

    gridSettings->addWidget(lblFileName, 1, 0);
    gridSettings->addWidget(m_cmbFileName, 1, 1);
    gridSettings->addWidget(m_btnBrowse, 1, 2);

    // Machine file format row
    auto* lblFormat = new QLabel(tr("Machine file format:"), this);
    m_cmbFormat = new QComboBox(this);
    for (const auto& cfg : m_postConfigs) {
        m_cmbFormat->addItem(QString::fromStdString(cfg.name));
    }

    gridSettings->addWidget(lblFormat, 2, 0);
    gridSettings->addWidget(m_cmbFormat, 2, 1, 1, 2);

    rightSettingsLayout->addLayout(gridSettings);

    // Bottom Action Buttons (Save & Close)
    auto* btnActionLayout = new QHBoxLayout();
    btnActionLayout->addStretch(1);

    m_btnSave = new QPushButton(tr("Save"), this);
    m_btnSave->setDefault(true);
    m_btnSave->setObjectName(QStringLiteral("PrimaryAction"));

    m_btnClose = new QPushButton(tr("Close"), this);

    btnActionLayout->addWidget(m_btnSave);
    btnActionLayout->addWidget(m_btnClose);

    rightSettingsLayout->addLayout(btnActionLayout);
    bottomLayout->addLayout(rightSettingsLayout, 2);

    mainLayout->addLayout(bottomLayout);

    // =======================================================================
    // Event Connections
    // =======================================================================
    connect(m_btnMoveRight, &QPushButton::clicked, this, &SaveToolpathsDialog::onMoveRight);
    connect(m_btnMoveLeft, &QPushButton::clicked, this, &SaveToolpathsDialog::onMoveLeft);
    connect(m_btnMoveAllLeft, &QPushButton::clicked, this, &SaveToolpathsDialog::onMoveAllLeft);
    connect(m_btnMoveUp, &QPushButton::clicked, this, &SaveToolpathsDialog::onMoveUp);
    connect(m_btnMoveDown, &QPushButton::clicked, this, &SaveToolpathsDialog::onMoveDown);

    connect(m_treeAvailable, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem*, int) {
        onMoveRight();
    });
    connect(m_treeToSave, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem*, int) {
        onMoveLeft();
    });

    connect(m_btnBrowse, &QPushButton::clicked, this, &SaveToolpathsDialog::onBrowseSaveFile);
    connect(m_btnSpoolDir, &QPushButton::clicked, this, &SaveToolpathsDialog::onChangeSpoolDir);
    connect(m_cmbFormat, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SaveToolpathsDialog::onFormatChanged);
    connect(m_chkSpindleDwell, &QCheckBox::toggled, m_spnDwellSeconds, &QDoubleSpinBox::setEnabled);

    connect(m_btnSave, &QPushButton::clicked, this, &SaveToolpathsDialog::onSaveClicked);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::close);
}

void SaveToolpathsDialog::updateToolpaths(
    const std::vector<cam::Toolpath>& availableToolpaths,
    const core::StockMaterial& stock,
    int preSelectedToolpathId
) {
    // Only preserve previously queued items if NO explicit preselection was given
    std::vector<int> savedIds;
    if (preSelectedToolpathId <= 0 && m_treeToSave) {
        for (int i = 0; i < m_treeToSave->topLevelItemCount(); ++i) {
            int id = m_treeToSave->topLevelItem(i)->data(0, Qt::UserRole).toInt();
            savedIds.push_back(id);
        }
    }

    m_allToolpaths = availableToolpaths;
    m_stock = stock;
    if (preSelectedToolpathId > 0) {
        m_preSelectedId = preSelectedToolpathId;
    }

    if (!m_treeAvailable || !m_treeToSave) return;

    m_treeAvailable->clear();
    m_treeToSave->clear();

    for (const auto& tp : m_allToolpaths) {
        bool inSave = false;
        if (preSelectedToolpathId > 0) {
            inSave = (tp.id == preSelectedToolpathId);
        } else if (!savedIds.empty()) {
            inSave = (std::find(savedIds.begin(), savedIds.end(), tp.id) != savedIds.end());
        } else if (m_preSelectedId > 0) {
            inSave = (tp.id == m_preSelectedId);
        }

        if (inSave) {
            m_treeToSave->addTopLevelItem(createToolpathItem(tp));
        } else {
            m_treeAvailable->addTopLevelItem(createToolpathItem(tp));
        }
    }

    // Fallback: if queue is empty, default to first available
    if (m_treeToSave->topLevelItemCount() == 0 && m_treeAvailable->topLevelItemCount() > 0) {
        auto* item = m_treeAvailable->takeTopLevelItem(0);
        m_treeToSave->addTopLevelItem(item);
    }

    if (m_treeToSave->topLevelItemCount() > 0) {
        m_treeToSave->setCurrentItem(m_treeToSave->topLevelItem(0));
    }
}

void SaveToolpathsDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (m_btnBrowse) {
        m_btnBrowse->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/doc-open.svg"), m_isLight));
    }
    if (m_btnMoveRight) {
        m_btnMoveRight->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-right.svg"), m_isLight));
    }
    if (m_btnMoveLeft) {
        m_btnMoveLeft->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-left.svg"), m_isLight));
    }
    if (m_btnMoveUp) {
        m_btnMoveUp->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-up.svg"), m_isLight));
    }
    if (m_btnMoveDown) {
        m_btnMoveDown->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/arrow-down.svg"), m_isLight));
    }
}

QTreeWidgetItem* SaveToolpathsDialog::createToolpathItem(const cam::Toolpath& tp) {
    auto* item = new QTreeWidgetItem();
    item->setText(0, QString::number(tp.tool.toolNumber));
    QString nameText = QString::fromStdString(tp.name);
    if (!tp.isCalculated) {
        nameText += tr(" [Pending]");
        item->setForeground(1, QBrush(m_isLight ? QColor(180, 83, 9) : QColor(255, 179, 0)));
    } else if (tp.isOutdated) {
        nameText += tr(" [Outdated]");
        item->setForeground(1, QBrush(m_isLight ? QColor(194, 65, 12) : QColor(245, 158, 11)));
    }
    item->setText(1, nameText);
    item->setText(2, QString::fromStdString(tp.tool.name));
    item->setData(0, Qt::UserRole, tp.id);

    // Tooltip with detailed tool & machining parameters
    const core::Unit u = core::AppSettings::instance().data().displayUnit;
    const int lenDec = core::AppSettings::decimalsForUnit(u);
    const int rateDec = (u == core::Unit::Inches) ? 2 : 1;
    const QString lenSfx = core::AppSettings::suffixForUnit(u);
    const QString rateSfx = core::AppSettings::rateSuffixForUnit(u);
    QString tip = tr("ID: %1\nStrategy: %2\nTool: %3 (No. %4)\nSpindle: %5 RPM\nFeed: %6%10\nPlunge: %7%10\nCut Depth: %8 to %9%11")
        .arg(tp.id)
        .arg(QString::fromStdString(cam::strategyToString(tp.strategy)))
        .arg(QString::fromStdString(tp.tool.name))
        .arg(tp.tool.toolNumber)
        .arg(tp.spindleSpeed)
        .arg(core::AppSettings::mmToUnit(tp.feedRate, u), 0, 'f', rateDec)
        .arg(core::AppSettings::mmToUnit(tp.plungeRate, u), 0, 'f', rateDec)
        .arg(core::AppSettings::mmToUnit(tp.startDepth, u), 0, 'f', lenDec)
        .arg(core::AppSettings::mmToUnit(tp.targetDepth, u), 0, 'f', lenDec)
        .arg(rateSfx, lenSfx);
    if (!tp.isCalculated) {
        tip += tr("\nStatus: Pending calculation");
    } else if (tp.isOutdated) {
        tip += tr("\nStatus: Outdated (source geometry changed)");
    }
    item->setToolTip(0, tip);
    item->setToolTip(1, tip);
    item->setToolTip(2, tip);
    return item;
}

SaveToolpathsDialog::ExportSafetyAudit SaveToolpathsDialog::auditExportQueue(const std::vector<cam::Toolpath>& queue) const {
    ExportSafetyAudit audit;
    for (const auto& tp : queue) {
        const QString tpName = QString::fromStdString(tp.name);
        if (!tp.isCalculated || tp.points.empty()) {
            audit.outdatedOrPendingIds.push_back(tp.id);
            audit.outdatedOrPendingNames.push_back(tr("%1 (Pending / Empty)").arg(tpName));
            continue;
        }
        if (tp.isOutdated) {
            audit.outdatedOrPendingIds.push_back(tp.id);
            audit.outdatedOrPendingNames.push_back(tr("%1 (Outdated)").arg(tpName));
        }
        const auto safety = cam::auditToolpathSafety(tp, m_stock);
        if (!safety.passed()) {
            audit.hazardSummaries.push_back(
                tr("%1: %2 (Rapid gouges: %3, Bottom violations: %4)")
                    .arg(tpName)
                    .arg(QString::fromStdString(safety.summary))
                    .arg(safety.rapidGougeCount)
                    .arg(safety.depthViolationCount));
        }
    }
    return audit;
}

const cam::Toolpath* SaveToolpathsDialog::findToolpathById(int id) const {
    for (const auto& tp : m_allToolpaths) {
        if (tp.id == id) return &tp;
    }
    return nullptr;
}

void SaveToolpathsDialog::populateAvailableList() {
    m_treeAvailable->clear();
    m_treeToSave->clear();

    for (const auto& tp : m_allToolpaths) {
        if (tp.isLegacyReference) continue;
        if (tp.id == m_preSelectedId) {
            m_treeToSave->addTopLevelItem(createToolpathItem(tp));
        } else {
            m_treeAvailable->addTopLevelItem(createToolpathItem(tp));
        }
    }

    // Default to the first toolpath if none was pre-selected and save queue is empty
    if (m_treeToSave->topLevelItemCount() == 0 && m_treeAvailable->topLevelItemCount() > 0) {
        auto* item = m_treeAvailable->takeTopLevelItem(0);
        m_treeToSave->addTopLevelItem(item);
    }

    if (m_treeToSave->topLevelItemCount() > 0) {
        m_treeToSave->setCurrentItem(m_treeToSave->topLevelItem(0));
    }
}

void SaveToolpathsDialog::onMoveRight() {
    const auto selected = m_treeAvailable->selectedItems();
    if (selected.isEmpty()) return;

    for (auto* item : selected) {
        int idx = m_treeAvailable->indexOfTopLevelItem(item);
        if (idx >= 0) {
            auto* taken = m_treeAvailable->takeTopLevelItem(idx);
            m_treeToSave->addTopLevelItem(taken);
            m_treeToSave->setCurrentItem(taken);
        }
    }
}

void SaveToolpathsDialog::onMoveLeft() {
    const auto selected = m_treeToSave->selectedItems();
    if (selected.isEmpty()) return;

    for (auto* item : selected) {
        int idx = m_treeToSave->indexOfTopLevelItem(item);
        if (idx >= 0) {
            auto* taken = m_treeToSave->takeTopLevelItem(idx);
            m_treeAvailable->addTopLevelItem(taken);
            m_treeAvailable->setCurrentItem(taken);
        }
    }
}

void SaveToolpathsDialog::onMoveAllLeft() {
    while (m_treeToSave->topLevelItemCount() > 0) {
        auto* item = m_treeToSave->takeTopLevelItem(0);
        m_treeAvailable->addTopLevelItem(item);
    }
}

void SaveToolpathsDialog::onMoveUp() {
    auto* item = m_treeToSave->currentItem();
    if (!item) return;

    int idx = m_treeToSave->indexOfTopLevelItem(item);
    if (idx <= 0) return;

    m_treeToSave->setSortingEnabled(false);
    auto* taken = m_treeToSave->takeTopLevelItem(idx);
    m_treeToSave->insertTopLevelItem(idx - 1, taken);
    m_treeToSave->setCurrentItem(taken);
}

void SaveToolpathsDialog::onMoveDown() {
    auto* item = m_treeToSave->currentItem();
    if (!item) return;

    int idx = m_treeToSave->indexOfTopLevelItem(item);
    if (idx < 0 || idx >= m_treeToSave->topLevelItemCount() - 1) return;

    m_treeToSave->setSortingEnabled(false);
    auto* taken = m_treeToSave->takeTopLevelItem(idx);
    m_treeToSave->insertTopLevelItem(idx + 1, taken);
    m_treeToSave->setCurrentItem(taken);
}

void SaveToolpathsDialog::onBrowseSaveFile() {
    const auto cfg = selectedPostConfig();
    QString filter = tr("%1 (*%2);;All Files (*)")
        .arg(QString::fromStdString(cfg.name))
        .arg(QString::fromStdString(cfg.fileExtension));

    QString defaultPath = QDir(outputDirectory()).filePath(outputFileName());
    if (!defaultPath.endsWith(QString::fromStdString(cfg.fileExtension))) {
        defaultPath += QString::fromStdString(cfg.fileExtension);
    }

    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        tr("Save Toolpath Output"),
        defaultPath,
        filter
    );

    if (!selectedPath.isEmpty()) {
        QFileInfo fi(selectedPath);
        m_txtSaveDir->setText(fi.absolutePath());
        m_cmbFileName->setEditText(fi.fileName());
    }
}

void SaveToolpathsDialog::onChangeSpoolDir() {
    const QString dir = QFileDialog::getExistingDirectory(
        this,
        tr("Select Spool Directory"),
        outputDirectory()
    );
    if (!dir.isEmpty()) {
        m_txtSaveDir->setText(dir);
    }
}

void SaveToolpathsDialog::onFormatChanged(int) {
    updateFormatExtensions();
    updateMachineControlAvailability();
}

void SaveToolpathsDialog::updateMachineControlAvailability() {
    if (!m_chkConstantVelocity) return;
    const bool supportsCV = selectedPostConfig().supportsConstantVelocity();
    m_chkConstantVelocity->setEnabled(supportsCV);
    m_chkConstantVelocity->setToolTip(supportsCV
        ? tr("Emit G64 Constant Velocity path-blending mode in program header for smooth 3D feeds.")
        : tr("Constant Velocity (G64) is unavailable for the selected GRBL post-processor."));
}

void SaveToolpathsDialog::updateFormatExtensions() {
    const auto cfg = selectedPostConfig();
    QString curName = outputFileName();
    if (curName.contains('.')) {
        int dot = curName.lastIndexOf('.');
        curName = curName.left(dot);
    }
    curName += QString::fromStdString(cfg.fileExtension);
    m_cmbFileName->setEditText(curName);
}

std::vector<cam::Toolpath> SaveToolpathsDialog::toolpathsToSave() const {
    std::vector<cam::Toolpath> list;
    list.reserve(m_treeToSave->topLevelItemCount());

    for (int i = 0; i < m_treeToSave->topLevelItemCount(); ++i) {
        auto* item = m_treeToSave->topLevelItem(i);
        int id = item->data(0, Qt::UserRole).toInt();
        const auto* tp = findToolpathById(id);
        if (tp) {
            list.push_back(*tp);
        }
    }
    return list;
}

postp::PostConfig SaveToolpathsDialog::selectedPostConfig() const {
    int idx = m_cmbFormat->currentIndex();
    if (idx >= 0 && idx < static_cast<int>(m_postConfigs.size())) {
        return m_postConfigs[idx];
    }
    if (!m_postConfigs.empty()) {
        return m_postConfigs[0];
    }
    return postp::PostProcessor::createMach3Preset();
}

QString SaveToolpathsDialog::outputDirectory() const {
    QString d = m_txtSaveDir->text().trimmed();
    if (d.isEmpty()) {
        d = QDir::homePath();
    }
    return d;
}

QString SaveToolpathsDialog::outputFileName() const {
    QString n = m_cmbFileName->currentText().trimmed();
    if (n.isEmpty()) {
        n = m_programName;
    }
    return n;
}

bool SaveToolpathsDialog::saveSeparateFiles() const {
    return m_chkSeparateFiles->isChecked();
}

bool SaveToolpathsDialog::appendDetails() const {
    return m_chkAppendDetails->isChecked();
}

bool SaveToolpathsDialog::addHomeMove() const {
    return m_chkAddHomeMove->isChecked();
}

void SaveToolpathsDialog::onSaveClicked() {
    auto toSave = toolpathsToSave();
    if (toSave.empty()) {
        QMessageBox::warning(this, tr("Save Toolpaths"),
            tr("Please add at least one toolpath to 'Toolpaths to save' list."));
        return;
    }

    const auto safetyMode = core::AppSettings::instance().data().gcodeSafetyMode;
    if (safetyMode != core::GCodeSafetyMode::Off) {
        const auto audit = auditExportQueue(toSave);
        if (audit.hasIssues()) {
            QString msg = tr("Pre-export safety checks found issues in the selected G-code queue:\n");
            if (!audit.outdatedOrPendingNames.isEmpty()) {
                msg += tr("\nOutdated / Uncalculated toolpaths:\n  - ") +
                       audit.outdatedOrPendingNames.join(QStringLiteral("\n  - ")) + QStringLiteral("\n");
            }
            if (!audit.hazardSummaries.isEmpty()) {
                msg += tr("\nMachining safety warnings:\n  - ") +
                       audit.hazardSummaries.join(QStringLiteral("\n  - ")) + QStringLiteral("\n");
            }

            if (safetyMode == core::GCodeSafetyMode::StrictBlock) {
                QMessageBox box(this);
                box.setIcon(QMessageBox::Warning);
                box.setWindowTitle(tr("G-Code Export Blocked (Strict Safety)"));
                box.setText(msg);
                QPushButton* btnRecalc = nullptr;
                if (!audit.outdatedOrPendingIds.empty() && audit.hazardSummaries.isEmpty() && m_recalcCallback) {
                    btnRecalc = box.addButton(tr("Recalculate & Save"), QMessageBox::AcceptRole);
                }
                box.addButton(tr("Cancel"), QMessageBox::RejectRole);
                box.exec();
                if (!btnRecalc || box.clickedButton() != btnRecalc) {
                    return;
                }
                std::vector<cam::Toolpath> updatedAll;
                QString errMsg;
                if (!m_recalcCallback(audit.outdatedOrPendingIds, updatedAll, &errMsg)) {
                    QMessageBox::warning(this, tr("Recalculation Failed"),
                        errMsg.isEmpty() ? tr("Failed to recalculate selected toolpaths.") : errMsg);
                    return;
                }
                updateToolpaths(updatedAll, m_stock, m_preSelectedId);
                toSave = toolpathsToSave();
                if (auditExportQueue(toSave).hasIssues()) {
                    QMessageBox::warning(this, tr("G-Code Export Blocked (Strict Safety)"),
                        tr("Safety issues remain after recalculation. Export was cancelled."));
                    return;
                }
            } else {
                // SmartWarning
                QMessageBox box(this);
                box.setIcon(QMessageBox::Warning);
                box.setWindowTitle(tr("G-Code Export Safety Warning"));
                box.setText(msg);
                QPushButton* btnRecalc = nullptr;
                if (!audit.outdatedOrPendingIds.empty() && m_recalcCallback) {
                    btnRecalc = box.addButton(tr("Recalculate & Save"), QMessageBox::AcceptRole);
                }
                auto* btnSaveAnyway = box.addButton(tr("Save Anyway"), QMessageBox::DestructiveRole);
                auto* btnCancel = box.addButton(tr("Cancel"), QMessageBox::RejectRole);
                box.setDefaultButton(btnRecalc ? btnRecalc : btnCancel);
                box.exec();
                if (box.clickedButton() == btnCancel || box.clickedButton() == nullptr) {
                    return;
                }
                if (btnRecalc && box.clickedButton() == btnRecalc) {
                    std::vector<cam::Toolpath> updatedAll;
                    QString errMsg;
                    if (!m_recalcCallback(audit.outdatedOrPendingIds, updatedAll, &errMsg)) {
                        QMessageBox::warning(this, tr("Recalculation Failed"),
                            errMsg.isEmpty() ? tr("Failed to recalculate selected toolpaths.") : errMsg);
                        return;
                    }
                    updateToolpaths(updatedAll, m_stock, m_preSelectedId);
                    toSave = toolpathsToSave();
                    const auto postAudit = auditExportQueue(toSave);
                    if (!postAudit.hazardSummaries.isEmpty()) {
                        const auto proceed = QMessageBox::warning(
                            this,
                            tr("Safety Warning After Recalculation"),
                            postAudit.hazardSummaries.join(QStringLiteral("\n")) +
                                tr("\n\nProceed with G-code export anyway?"),
                            QMessageBox::Yes | QMessageBox::Cancel,
                            QMessageBox::Cancel);
                        if (proceed != QMessageBox::Yes) {
                            return;
                        }
                    }
                } else if (box.clickedButton() != btnSaveAnyway) {
                    return;
                }
            }
        }
    }

    auto cfg = selectedPostConfig();
    cfg.enableMistCoolant = m_chkMistCoolant->isChecked();
    cfg.enableFloodCoolant = m_chkFloodCoolant->isChecked();
    cfg.enableSpindleDwell = m_chkSpindleDwell->isChecked();
    cfg.spindleDwellSeconds = m_spnDwellSeconds->value();
    cfg.enableToolChangePause = m_chkToolChangePause->isChecked();
    cfg.enableConstantVelocity =
        m_chkConstantVelocity->isEnabled() &&
        (cfg.enableConstantVelocity || m_chkConstantVelocity->isChecked());

    // Check ATC compatibility for multi-tool single-file export
    if (!saveSeparateFiles() && toSave.size() > 1) {
        bool hasDifferentTools = false;
        int firstToolNum = toSave[0].tool.toolNumber;
        for (size_t i = 1; i < toSave.size(); ++i) {
            if (toSave[i].tool.toolNumber != firstToolNum) {
                hasDifferentTools = true;
                break;
            }
        }
        if (hasDifferentTools && !cfg.supportsToolChange) {
            QMessageBox::warning(
                this,
                tr("Tool Change Not Supported"),
                tr("The selected post-processor (%1) does not support automatic tool changing (ATC).\n\n"
                                "The toolpaths in the save queue use multiple different tools. "
                                "Please select an ATC post-processor or check 'Save toolpaths to separate files'.")
                    .arg(QString::fromStdString(cfg.name))
            );
            return;
        }
    }

    m_postProcessor.setConfig(cfg);

    const QString dirPath = outputDirectory();
    QDir().mkpath(dirPath);

    bool success = false;
    QString baseName = outputFileName();
    if (baseName.endsWith(QString::fromStdString(cfg.fileExtension), Qt::CaseInsensitive)) {
        baseName.chop(static_cast<int>(cfg.fileExtension.length()));
    }

    if (saveSeparateFiles()) {
        std::vector<std::string> writtenPaths;
        success = m_postProcessor.exportMultipleFiles(
            dirPath.toStdString(),
            toSave,
            baseName.toStdString(),
            &m_stock,
            appendDetails(),
            addHomeMove(),
            &writtenPaths
        );
        if (success) {
            saveSettings();
            QMessageBox::information(this, tr("Toolpaths Saved"),
                tr("Successfully exported %1 separate toolpath files to:\n%2")
                    .arg(writtenPaths.size())
                    .arg(dirPath));
        } else {
            QMessageBox::critical(this, tr("Save Error"),
                tr("Failed to write toolpath files to directory:\n") + dirPath);
        }
    } else {
        if (appendDetails()) {
            auto sanitize = [](QString s) {
                for (auto& c : s) {
                    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '\"' || c == '<' || c == '>' || c == '|') {
                        c = '_';
                    }
                }
                return s;
            };
            if (toSave.size() == 1) {
                const QString tName = QString::fromStdString(toSave[0].tool.name).trimmed();
                if (!tName.isEmpty()) {
                    baseName += QStringLiteral("_") + sanitize(tName);
                }
            } else {
                bool sameTool = true;
                for (size_t i = 1; i < toSave.size(); ++i) {
                    if (toSave[i].tool.toolNumber != toSave[0].tool.toolNumber) {
                        sameTool = false;
                        break;
                    }
                }
                if (sameTool) {
                    const QString tName = QString::fromStdString(toSave[0].tool.name).trimmed();
                    if (!tName.isEmpty()) {
                        baseName += QStringLiteral("_") + sanitize(tName);
                    }
                } else {
                    baseName += QStringLiteral("_MultiTool");
                }
            }
        }

        QString fullPath = QDir(dirPath).filePath(baseName + QString::fromStdString(cfg.fileExtension));
        success = m_postProcessor.exportMultiToolpathToFile(
            fullPath.toStdString(),
            toSave,
            baseName.toStdString(),
            &m_stock,
            addHomeMove()
        );
        if (success) {
            saveSettings();
            QMessageBox::information(this, tr("Toolpath Saved"),
                tr("Toolpath G-Code successfully exported to:\n") + fullPath);
        } else {
            QMessageBox::critical(this, tr("Save Error"),
                tr("Failed to write G-Code to file:\n") + fullPath);
        }
    }
}

void SaveToolpathsDialog::saveSettings() {
    QSettings settings = core::AppSettings::createSettings();
    settings.setValue(QStringLiteral("ToolpathSave/LastDir"), m_txtSaveDir->text());
    settings.setValue(QStringLiteral("ToolpathSave/FormatIndex"), m_cmbFormat->currentIndex());
    settings.setValue(QStringLiteral("ToolpathSave/FormatName"), m_cmbFormat->currentText());

    // MRU Recent Names (keep up to 10)
    QString currentName = outputFileName();
    if (!currentName.isEmpty()) {
        QStringList recentNames = settings.value(QStringLiteral("ToolpathSave/RecentNames")).toStringList();
        recentNames.removeAll(currentName);
        recentNames.prepend(currentName);
        while (recentNames.size() > 10) {
            recentNames.removeLast();
        }
        settings.setValue(QStringLiteral("ToolpathSave/RecentNames"), recentNames);
    }
}

void SaveToolpathsDialog::applyGCodeDefaultsFromPreferences() {
    const auto& prefs = core::AppSettings::instance().data();

    if (m_chkSeparateFiles) m_chkSeparateFiles->setChecked(prefs.gcodeSeparateFiles);
    if (m_chkAppendDetails) m_chkAppendDetails->setChecked(prefs.gcodeAppendDetails);
    if (m_chkAddHomeMove) m_chkAddHomeMove->setChecked(prefs.gcodeAddHomeMove);

    if (m_chkMistCoolant) m_chkMistCoolant->setChecked(prefs.gcodeMistCoolant);
    if (m_chkFloodCoolant) m_chkFloodCoolant->setChecked(prefs.gcodeFloodCoolant);
    if (m_chkSpindleDwell) m_chkSpindleDwell->setChecked(prefs.gcodeSpindleDwell);
    if (m_spnDwellSeconds) {
        m_spnDwellSeconds->setValue(prefs.gcodeSpindleDwellSeconds);
        m_spnDwellSeconds->setEnabled(prefs.gcodeSpindleDwell);
    }
    if (m_chkToolChangePause) m_chkToolChangePause->setChecked(prefs.gcodeToolChangePause);
    if (m_chkConstantVelocity) m_chkConstantVelocity->setChecked(prefs.gcodeConstantVelocity);
    updateMachineControlAvailability();
}

void SaveToolpathsDialog::applyPreferencesDefaults() {
    QSettings settings = core::AppSettings::createSettings();
    const auto& prefs = core::AppSettings::instance().data();

    QString dirToUse;
    if (prefs.gcodeFolderMode == core::GCodeFolderMode::AlwaysUseDefault &&
        !prefs.defaultGCodeDir.trimmed().isEmpty()) {
        dirToUse = prefs.defaultGCodeDir.trimmed();
    } else {
        dirToUse = settings.value(QStringLiteral("ToolpathSave/LastDir"), QDir::homePath()).toString();
    }
    if (m_txtSaveDir) {
        m_txtSaveDir->setText(dirToUse);
    }

    if (m_cmbFormat && !prefs.defaultPostProcessor.trimmed().isEmpty()) {
        const int idx = m_cmbFormat->findText(prefs.defaultPostProcessor.trimmed());
        if (idx >= 0) {
            m_cmbFormat->setCurrentIndex(idx);
            updateFormatExtensions();
        }
    }

    applyGCodeDefaultsFromPreferences();
}

void SaveToolpathsDialog::loadSettings() {
    QSettings settings = core::AppSettings::createSettings();
    const auto& prefs = core::AppSettings::instance().data();

    QString targetDir;
    if (prefs.gcodeFolderMode == core::GCodeFolderMode::AlwaysUseDefault &&
        !prefs.defaultGCodeDir.trimmed().isEmpty()) {
        targetDir = prefs.defaultGCodeDir.trimmed();
    } else {
        targetDir = settings.value(QStringLiteral("ToolpathSave/LastDir"), QDir::homePath()).toString();
    }
    m_txtSaveDir->setText(targetDir);

    QString preferredFmt = prefs.defaultPostProcessor.trimmed();
    if (preferredFmt.isEmpty()) {
        preferredFmt = settings.value(QStringLiteral("ToolpathSave/FormatName")).toString();
    }
    if (!preferredFmt.isEmpty()) {
        int idx = m_cmbFormat->findText(preferredFmt);
        if (idx >= 0) {
            m_cmbFormat->setCurrentIndex(idx);
        } else {
            m_cmbFormat->setCurrentIndex(0);
        }
    } else {
        m_cmbFormat->setCurrentIndex(0);
    }

    applyGCodeDefaultsFromPreferences();

    // MRU Recent Names (load up to 10)
    QStringList recentNames = settings.value(QStringLiteral("ToolpathSave/RecentNames")).toStringList();
    m_cmbFileName->clear();
    for (const auto& name : recentNames) {
        if (!name.trimmed().isEmpty()) {
            m_cmbFileName->addItem(name.trimmed());
        }
    }
    if (!m_programName.isEmpty() && m_programName != QStringLiteral("DEGMILL_JOB")) {
        m_cmbFileName->setEditText(m_programName);
    } else if (m_cmbFileName->count() > 0) {
        m_cmbFileName->setCurrentIndex(0);
    } else {
        m_cmbFileName->setEditText(m_programName);
    }

    updateFormatExtensions();
}

} // namespace degmill::ui
