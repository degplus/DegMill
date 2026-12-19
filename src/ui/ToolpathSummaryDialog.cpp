// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/ToolpathSummaryDialog.hpp"
#include "ui/ThemeIcon.hpp"
#include "ui/UnitSpinHelper.hpp"
#include "ui/UiTranslationHelpers.hpp"
#include "cam/ToolpathMetrics.hpp"
#include "core/AppSettings.hpp"
#include <QApplication>
#include <QPalette>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSignalBlocker>
#include <QPushButton>
#include <QTextEdit>
#include <QFontDatabase>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QFile>
#include <QTextStream>
#include <QPrinter>
#include <QPrintDialog>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QLineEdit>
#include <QAbstractItemView>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>

namespace degmill::ui {

ToolpathSummaryDialog::ToolpathSummaryDialog(
    const core::ProjectDocument& doc,
    const std::vector<cam::Toolpath>& toolpaths,
    int preSelectedToolpathId,
    QWidget* parent
)
    : QDialog(parent)
    , m_document(doc)
    , m_toolpaths(toolpaths)
    , m_preSelectedId(preSelectedToolpathId)
{
    // Fix Ubuntu / GNOME Mutter window manager maximization conflict by declaring explicit top-level window flags
    setWindowFlags(Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setWindowTitle(tr("Toolpath Summary Information"));
    resize(720, 580);
    setMinimumSize(560, 420);

    m_displayUnit = core::AppSettings::instance().data().displayUnit;
    setupUi();
    populateScopeCombo();
    loadSettings();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &ToolpathSummaryDialog::updateDisplayUnits);
    onCalculate();
}

void ToolpathSummaryDialog::setupUi() {
    const bool isLight = QApplication::palette().color(QPalette::Window).lightness() > 128;
    setStyleSheet(isLight
        ? QStringLiteral(
            "QLabel:disabled { color: #94A3B8; }"
            "QDoubleSpinBox:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #CBD5E1; }"
            "QCheckBox:disabled { color: #94A3B8; }")
        : QStringLiteral(
            "QLabel:disabled { color: #52525B; }"
            "QDoubleSpinBox:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
            "QCheckBox:disabled { color: #52525B; }"));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    // -----------------------------------------------------------------------
    // Top Control Bar: Controls for clean CAD/CAM clarity
    // -----------------------------------------------------------------------
    auto* topLayout = new QHBoxLayout();
    topLayout->setSpacing(8);

    m_btnSave = new QPushButton(ThemeIcon::get(QStringLiteral(":/icons/icons/file/doc-save.svg"), isLight), tr("Save..."), this);
    m_btnSave->setToolTip(tr("Save summary report to text file (*.txt)"));
    topLayout->addWidget(m_btnSave);

    m_btnPrint = new QPushButton(tr("Print..."), this);
    m_btnPrint->setToolTip(tr("Print summary report or export to PDF"));
    topLayout->addWidget(m_btnPrint);

    topLayout->addSpacing(10);

    auto* lblRapid = new QLabel(tr("Rapid Rate:"), this);
    topLayout->addWidget(lblRapid);

    m_spinRapidRate = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spinRapidRate, SpinUnitKind::FeedRate, 100.0, 100000.0, 500.0, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinRapidRate, 10000.0, m_displayUnit, true);
    m_spinRapidRate->setFixedWidth(138);
    topLayout->addWidget(m_spinRapidRate);

    auto* lblMult = new QLabel(tr("Scale Multiplier:"), this);
    topLayout->addWidget(lblMult);

    m_spinMultiplier = new QDoubleSpinBox(this);
    m_spinMultiplier->setRange(0.1, 10000.0);
    m_spinMultiplier->setDecimals(2);
    m_spinMultiplier->setSingleStep(1.0);
    m_spinMultiplier->setValue(1.0);
    m_spinMultiplier->setFixedWidth(80);
    m_spinMultiplier->setToolTip(tr("Batch / pieces quantity multiplier (e.g. 5 for a batch of 5 parts)"));
    topLayout->addWidget(m_spinMultiplier);

    m_btnCalculate = new QPushButton(tr("Calculate"), this);
    m_btnCalculate->setObjectName(QStringLiteral("PrimaryAction"));
    m_btnCalculate->setDefault(true);
    topLayout->addWidget(m_btnCalculate);

    topLayout->addStretch(1);
    mainLayout->addLayout(topLayout);

    // Kinematic Machine Acceleration Row
    auto* kinLayout = new QHBoxLayout();
    kinLayout->setSpacing(8);

    m_chkUseAccelLimits = new QCheckBox(tr("Accel Limits:"), this);
    m_chkUseAccelLimits->setToolTip(
        tr("Enable per-axis X / Y / Z acceleration limits and junction look-ahead time estimation"));
    kinLayout->addWidget(m_chkUseAccelLimits);

    auto makeAccelControl = [&](const QString& axisText, QLabel*& outLbl, QDoubleSpinBox*& outSpin, double initMmS2) {
        outLbl = new QLabel(axisText, this);
        outSpin = new QDoubleSpinBox(this);
        UnitSpinHelper::configure(outSpin, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, m_displayUnit);
        UnitSpinHelper::writeMm(outSpin, initMmS2, m_displayUnit, true);
        outSpin->setFixedWidth(122);
        kinLayout->addWidget(outLbl);
        kinLayout->addWidget(outSpin);
    };
    makeAccelControl(QStringLiteral("X:"), m_lblAccelX, m_spinAccelX, 500.0);
    makeAccelControl(QStringLiteral("Y:"), m_lblAccelY, m_spinAccelY, 500.0);
    makeAccelControl(QStringLiteral("Z:"), m_lblAccelZ, m_spinAccelZ, 250.0);
    kinLayout->addStretch(1);
    mainLayout->addLayout(kinLayout);

    // -----------------------------------------------------------------------
    // Scope Selector Row (Checkable Multi-Select Dropdown + All/Clear buttons)
    // -----------------------------------------------------------------------
    auto* scopeLayout = new QHBoxLayout();
    scopeLayout->setSpacing(8);

    auto* lblScope = new QLabel(tr("Scope:"), this);
    lblScope->setStyleSheet(QStringLiteral("font-weight: bold;"));
    scopeLayout->addWidget(lblScope);

    m_comboScope = new QComboBox(this);
    m_comboScope->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_scopeModel = new QStandardItemModel(this);
    m_comboScope->setModel(m_scopeModel);

    auto* lineEdit = new QLineEdit(this);
    lineEdit->setReadOnly(true);
    lineEdit->setStyleSheet(QStringLiteral(
        "QLineEdit { background: transparent; color: %1; border: none; font-weight: 500; padding-left: 4px; font-size: 12px; }")
        .arg(isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7")));
    m_comboScope->setLineEdit(lineEdit);

    // Keep dropdown view compact and scrollable for 30+ toolpaths
    m_comboScope->setMaxVisibleItems(10);
    if (m_comboScope->view()) {
        m_comboScope->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        m_comboScope->view()->viewport()->installEventFilter(this);
    }

    scopeLayout->addWidget(m_comboScope);

    m_btnSelectAll = new QPushButton(tr("All"), this);
    m_btnSelectAll->setToolTip(tr("Select all toolpaths for calculation"));
    scopeLayout->addWidget(m_btnSelectAll);

    m_btnClearAll = new QPushButton(tr("Clear"), this);
    m_btnClearAll->setToolTip(tr("Deselect all toolpaths"));
    scopeLayout->addWidget(m_btnClearAll);

    mainLayout->addLayout(scopeLayout);

    // -----------------------------------------------------------------------
    // Central Text Report Area (Monospace, Dark Studio Style)
    // -----------------------------------------------------------------------
    m_txtReport = new QTextEdit(this);
    m_txtReport->setReadOnly(true);
    QFont monoFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    monoFont.setPointSize(10);
    m_txtReport->setFont(monoFont);
    m_txtReport->setLineWrapMode(QTextEdit::NoWrap);
    mainLayout->addWidget(m_txtReport, 1);

    // -----------------------------------------------------------------------
    // Bottom Action Bar: Close
    // -----------------------------------------------------------------------
    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->addStretch(1);

    m_btnClose = new QPushButton(tr("Close"), this);
    m_btnClose->setFixedWidth(100);
    bottomLayout->addWidget(m_btnClose);

    mainLayout->addLayout(bottomLayout);

    // Connect signals
    connect(m_btnCalculate, &QPushButton::clicked, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_spinRapidRate, &QDoubleSpinBox::valueChanged, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_spinMultiplier, &QDoubleSpinBox::valueChanged, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_chkUseAccelLimits, &QCheckBox::toggled, this, [this](bool) {
        updateKinematicsEnablement();
        onCalculate();
    });
    connect(m_spinAccelX, &QDoubleSpinBox::valueChanged, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_spinAccelY, &QDoubleSpinBox::valueChanged, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_spinAccelZ, &QDoubleSpinBox::valueChanged, this, &ToolpathSummaryDialog::onCalculate);
    connect(m_btnSelectAll, &QPushButton::clicked, this, &ToolpathSummaryDialog::onSelectAllClicked);
    connect(m_btnClearAll, &QPushButton::clicked, this, &ToolpathSummaryDialog::onClearAllClicked);
    connect(m_btnSave, &QPushButton::clicked, this, &ToolpathSummaryDialog::onSaveReport);
    connect(m_btnPrint, &QPushButton::clicked, this, &ToolpathSummaryDialog::onPrintReport);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::accept);
}

bool ToolpathSummaryDialog::eventFilter(QObject* watched, QEvent* event) {
    if (m_comboScope && m_comboScope->view() && watched == m_comboScope->view()->viewport()) {
        if (event->type() == QEvent::MouseButtonRelease) {
            auto* mouseEvent = static_cast<QMouseEvent*>(event);
            QModelIndex idx = m_comboScope->view()->indexAt(mouseEvent->pos());
            if (idx.isValid() && m_scopeModel) {
                auto* item = m_scopeModel->itemFromIndex(idx);
                if (item) {
                    const Qt::CheckState newState = (item->checkState() == Qt::Checked) ? Qt::Unchecked : Qt::Checked;
                    item->setCheckState(newState);
                    return true; // Eat event to keep dropdown open for multi-selection!
                }
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

static QIcon createColorBadgeIcon(const QString& colorHex) {
    QPixmap pix(14, 14);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QColor col(colorHex);
    if (!col.isValid()) col = QColor(100, 100, 100);
    painter.setBrush(col);
    painter.setPen(QPen(col.darker(150), 1));
    painter.drawRoundedRect(1, 1, 12, 12, 2.5, 2.5);
    return QIcon(pix);
}

static QIcon createMasterAllIcon() {
    QPixmap pix(14, 14);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(QColor(41, 128, 185));
    painter.setPen(QPen(QColor(24, 90, 133), 1));
    painter.drawRoundedRect(1, 1, 12, 12, 2.5, 2.5);
    return QIcon(pix);
}

void ToolpathSummaryDialog::onSelectAllClicked() {
    if (!m_scopeModel) return;
    m_updatingScope = true;
    const int rowCount = m_scopeModel->rowCount();
    for (int r = 0; r < rowCount; ++r) {
        if (auto* item = m_scopeModel->item(r)) {
            item->setCheckState(Qt::Checked);
        }
    }
    m_updatingScope = false;
    updateScopeDisplayText();
    onCalculate();
}

void ToolpathSummaryDialog::onClearAllClicked() {
    if (!m_scopeModel) return;
    m_updatingScope = true;
    const int rowCount = m_scopeModel->rowCount();
    for (int r = 0; r < rowCount; ++r) {
        if (auto* item = m_scopeModel->item(r)) {
            item->setCheckState(Qt::Unchecked);
        }
    }
    m_updatingScope = false;
    updateScopeDisplayText();
    onCalculate();
}

void ToolpathSummaryDialog::populateScopeCombo() {
    m_updatingScope = true;
    m_scopeModel->clear();

    int totalCount = 0;
    for (const auto& tp : m_toolpaths) {
        if (!tp.isLegacyReference) ++totalCount;
    }

    // Row 0: "All Toolpaths" master toggle
    auto* allItem = new QStandardItem(tr("All Toolpaths (%1 total)").arg(totalCount));
    allItem->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
    allItem->setData(-1, Qt::UserRole);
    allItem->setIcon(createMasterAllIcon());

    const bool hasPreSelected = (m_preSelectedId > 0);
    allItem->setCheckState(hasPreSelected ? Qt::PartiallyChecked : Qt::Checked);
    m_scopeModel->appendRow(allItem);

    for (size_t i = 0; i < m_toolpaths.size(); ++i) {
        const auto& tp = m_toolpaths[i];
        if (tp.isLegacyReference) continue;
        QString label = QStringLiteral("[%1] %2 (%3) - %4")
            .arg(tp.id)
            .arg(QString::fromStdString(tp.name))
            .arg(translatedStrategyName(tp.strategy))
            .arg(QString::fromStdString(tp.tool.name));
        auto* item = new QStandardItem(label);
        item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        item->setData(tp.id, Qt::UserRole);
        item->setIcon(createColorBadgeIcon(QString::fromStdString(tp.colorHex)));

        if (hasPreSelected) {
            item->setCheckState(tp.id == m_preSelectedId ? Qt::Checked : Qt::Unchecked);
        } else {
            item->setCheckState(Qt::Checked);
        }
        m_scopeModel->appendRow(item);
    }

    connect(m_scopeModel, &QStandardItemModel::itemChanged,
            this, &ToolpathSummaryDialog::onScopeItemChanged);

    m_updatingScope = false;
    updateScopeDisplayText();
}

void ToolpathSummaryDialog::onScopeItemChanged(QStandardItem* item) {
    if (m_updatingScope || !item || !m_scopeModel) return;
    m_updatingScope = true;

    const int row = item->row();
    const int rowCount = m_scopeModel->rowCount();

    if (row == 0) {
        // Master "All Toolpaths" toggle
        const Qt::CheckState st = item->checkState();
        if (st == Qt::Checked || st == Qt::Unchecked) {
            for (int r = 1; r < rowCount; ++r) {
                if (auto* child = m_scopeModel->item(r)) {
                    child->setCheckState(st);
                }
            }
        }
    } else {
        // Individual toolpath item toggled
        int checkedCount = 0;
        for (int r = 1; r < rowCount; ++r) {
            if (auto* child = m_scopeModel->item(r)) {
                if (child->checkState() == Qt::Checked) {
                    checkedCount++;
                }
            }
        }
        const int totalChildren = rowCount - 1;
        if (auto* allItem = m_scopeModel->item(0)) {
            if (checkedCount == totalChildren) {
                allItem->setCheckState(Qt::Checked);
            } else if (checkedCount == 0) {
                allItem->setCheckState(Qt::Unchecked);
            } else {
                allItem->setCheckState(Qt::PartiallyChecked);
            }
        }
    }

    m_updatingScope = false;
    updateScopeDisplayText();
    onCalculate();
}

void ToolpathSummaryDialog::updateScopeDisplayText() {
    if (!m_comboScope || !m_comboScope->lineEdit() || !m_scopeModel) return;

    const int rowCount = m_scopeModel->rowCount();
    if (rowCount <= 1) {
        m_comboScope->lineEdit()->setText(tr("No Toolpaths Available"));
        return;
    }

    const int totalCount = rowCount - 1;
    int checkedCount = 0;
    QString singleName;

    for (int r = 1; r < rowCount; ++r) {
        if (auto* item = m_scopeModel->item(r)) {
            if (item->checkState() == Qt::Checked) {
                checkedCount++;
                singleName = item->text();
            }
        }
    }

    if (checkedCount == totalCount) {
        m_comboScope->lineEdit()->setText(tr("All Toolpaths (%1 total)").arg(totalCount));
    } else if (checkedCount == 0) {
        m_comboScope->lineEdit()->setText(tr("No Toolpaths Selected (0 of %1)").arg(totalCount));
    } else if (checkedCount == 1) {
        m_comboScope->lineEdit()->setText(singleName);
    } else {
        m_comboScope->lineEdit()->setText(tr("%1 of %2 Toolpaths Selected").arg(checkedCount).arg(totalCount));
    }
}

void ToolpathSummaryDialog::updateKinematicsEnablement() {
    const bool enabled = (m_chkUseAccelLimits && m_chkUseAccelLimits->isChecked());
    if (m_lblAccelX) m_lblAccelX->setEnabled(enabled);
    if (m_lblAccelY) m_lblAccelY->setEnabled(enabled);
    if (m_lblAccelZ) m_lblAccelZ->setEnabled(enabled);
    if (m_spinAccelX) m_spinAccelX->setEnabled(enabled);
    if (m_spinAccelY) m_spinAccelY->setEnabled(enabled);
    if (m_spinAccelZ) m_spinAccelZ->setEnabled(enabled);
}

void ToolpathSummaryDialog::updateDisplayUnits() {
    const core::Unit nextUnit = core::AppSettings::instance().data().displayUnit;
    if (nextUnit == m_displayUnit) return;
    const core::Unit prevUnit = m_displayUnit;
    UnitSpinHelper::convertUnits(m_spinRapidRate, SpinUnitKind::FeedRate, 100.0, 100000.0, 500.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinAccelX, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinAccelY, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, prevUnit, nextUnit);
    UnitSpinHelper::convertUnits(m_spinAccelZ, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, prevUnit, nextUnit);
    m_displayUnit = nextUnit;
    onCalculate();
}

void ToolpathSummaryDialog::loadSettings() {
    QSettings settings = core::AppSettings::createSettings();
    const auto& prefs = core::AppSettings::instance().data();
    const double rapid = settings.value(QStringLiteral("ToolpathSummary/RapidRate"), prefs.defaultRapidRateMmMin).toDouble();
    UnitSpinHelper::writeMm(m_spinRapidRate, rapid >= 100.0 ? rapid : prefs.defaultRapidRateMmMin, m_displayUnit, true);

    if (m_chkUseAccelLimits) {
        const QSignalBlocker b(m_chkUseAccelLimits);
        m_chkUseAccelLimits->setChecked(prefs.useMachineAccelerationLimits);
    }
    UnitSpinHelper::writeMm(m_spinAccelX, prefs.accelXMmS2, m_displayUnit, true);
    UnitSpinHelper::writeMm(m_spinAccelY, prefs.accelYMmS2, m_displayUnit, true);
    UnitSpinHelper::writeMm(m_spinAccelZ, prefs.accelZMmS2, m_displayUnit, true);
    updateKinematicsEnablement();
}

void ToolpathSummaryDialog::saveSettings() {
    QSettings settings = core::AppSettings::createSettings();
    settings.setValue(QStringLiteral("ToolpathSummary/RapidRate"), UnitSpinHelper::readMm(m_spinRapidRate, m_displayUnit));
}

std::vector<const cam::Toolpath*> ToolpathSummaryDialog::selectedToolpaths() const {
    std::vector<const cam::Toolpath*> result;
    if (!m_scopeModel) return result;

    const int rowCount = m_scopeModel->rowCount();
    for (int r = 1; r < rowCount; ++r) {
        const auto* item = m_scopeModel->item(r);
        if (item && item->checkState() == Qt::Checked) {
            const int id = item->data(Qt::UserRole).toInt();
            for (const auto& tp : m_toolpaths) {
                if (tp.id == id) {
                    result.push_back(&tp);
                    break;
                }
            }
        }
    }
    return result;
}

void ToolpathSummaryDialog::onCalculate() {
    saveSettings();

    const double rapidRate = UnitSpinHelper::readMm(m_spinRapidRate, m_displayUnit);
    const double multiplier = m_spinMultiplier->value();
    const auto toolpaths = selectedToolpaths();

    if (toolpaths.empty()) {
        m_txtReport->setPlainText(tr("No toolpaths selected. Check one or more toolpaths in the Scope dropdown."));
        return;
    }

    cam::KinematicTimeOptions kinematics;
    kinematics.enabled = (m_chkUseAccelLimits && m_chkUseAccelLimits->isChecked());
    kinematics.accelXMmS2 = m_spinAccelX ? UnitSpinHelper::readMm(m_spinAccelX, m_displayUnit) : 500.0;
    kinematics.accelYMmS2 = m_spinAccelY ? UnitSpinHelper::readMm(m_spinAccelY, m_displayUnit) : 500.0;
    kinematics.accelZMmS2 = m_spinAccelZ ? UnitSpinHelper::readMm(m_spinAccelZ, m_displayUnit) : 250.0;

    std::string report = cam::ToolpathMetricsCalculator::generateReportText(
        m_document, toolpaths, rapidRate, multiplier, m_displayUnit, kinematics
    );

    m_txtReport->setPlainText(QString::fromStdString(report));
}

void ToolpathSummaryDialog::onSaveReport() {
    QString defaultName = m_document.projectName();
    if (defaultName.isEmpty() || defaultName == QStringLiteral("Untitled")) {
        defaultName = QStringLiteral("toolpath_summary");
    } else {
        defaultName += QStringLiteral("_summary");
    }
    defaultName += QStringLiteral(".txt");

    const QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("Save Toolpath Summary Report"),
        defaultName,
        tr("Text Files (*.txt);;All Files (*)")
    );

    if (filePath.isEmpty()) {
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Save Error"),
                              tr("Could not write to file:\n%1").arg(filePath));
        return;
    }

    QTextStream out(&file);
    out << m_txtReport->toPlainText();
    file.close();

    QMessageBox::information(this, tr("Report Saved"),
                            tr("Toolpath summary successfully saved to:\n%1").arg(filePath));
}

void ToolpathSummaryDialog::onPrintReport() {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("Print Toolpath Summary"));
    if (dlg.exec() == QDialog::Accepted) {
        m_txtReport->print(&printer);
    }
}

} // namespace degmill::ui
