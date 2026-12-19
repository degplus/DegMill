// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolDatabaseDialog.hpp"
#include "ToolEditorDialog.hpp"
#include "ThemeIcon.hpp"
#include "core/AppSettings.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QStyle>
#include <QApplication>
#include <QFont>
#include <QKeyEvent>
#include <QShortcut>

namespace degmill::ui {

ToolDatabaseDialog::ToolDatabaseDialog(QWidget* parent, const std::string& dbPath)
    : QDialog(parent)
    , m_dbPath(dbPath) {
    if (qApp) {
        m_isLight = (qApp->palette().color(QPalette::Window).value() > 128);
    }
    setWindowTitle(tr("Tool Database"));
    setModal(true);
    resize(760, 500);

    if (m_dbPath.empty()) {
        QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(appData);
        m_dbPath = (appData + QStringLiteral("/tools.db")).toStdString();
    }

    m_db = std::make_unique<db::ToolDatabase>();
    m_db->open(m_dbPath);
    m_db->populateDefaultTools();

    setupUi();
    rebuildTree();
}

ToolDatabaseDialog::~ToolDatabaseDialog() = default;

void ToolDatabaseDialog::setPickerMode(bool picker) {
    m_pickerMode = picker;
    m_btnSelect->setText(picker ? tr("Select") : tr("OK"));
}

void ToolDatabaseDialog::selectToolByName(const std::string& toolName) {
    if (toolName.empty()) return;
    QString targetName = QString::fromStdString(toolName).trimmed();
    QString normName = targetName;
    normName.replace(QStringLiteral(" mm"), QStringLiteral("mm"));

    std::function<bool(QTreeWidgetItem*)> traverse = [&](QTreeWidgetItem* parent) -> bool {
        for (int i = 0; i < parent->childCount(); ++i) {
            auto* child = parent->child(i);
            int toolId = child->data(0, Qt::UserRole).toInt();
            if (toolId > 0) {
                QString itemText = child->text(0);
                QString normItemText = itemText;
                normItemText.replace(QStringLiteral(" mm"), QStringLiteral("mm"));

                if (itemText.contains(targetName, Qt::CaseInsensitive) ||
                    normItemText.contains(normName, Qt::CaseInsensitive)) {
                    QTreeWidgetItem* p = child->parent();
                    while (p) {
                        p->setExpanded(true);
                        p = p->parent();
                    }
                    m_treeTools->setCurrentItem(child);
                    m_treeTools->scrollToItem(child);
                    updateDetailsPanel(child);
                    return true;
                }
            }
            if (traverse(child)) return true;
        }
        return false;
    };

    if (m_treeTools->topLevelItemCount() > 0) {
        traverse(m_treeTools->topLevelItem(0));
    }
}

void ToolDatabaseDialog::selectToolById(int toolId) {
    if (toolId <= 0) return;
    std::function<bool(QTreeWidgetItem*)> traverse = [&](QTreeWidgetItem* parent) -> bool {
        for (int i = 0; i < parent->childCount(); ++i) {
            auto* child = parent->child(i);
            if (child->data(0, Qt::UserRole).toInt() == toolId) {
                QTreeWidgetItem* p = child->parent();
                while (p) {
                    p->setExpanded(true);
                    p = p->parent();
                }
                m_treeTools->setCurrentItem(child);
                m_treeTools->scrollToItem(child);
                updateDetailsPanel(child);
                return true;
            }
            if (traverse(child)) return true;
        }
        return false;
    };

    for (int i = 0; i < m_treeTools->topLevelItemCount(); ++i) {
        if (traverse(m_treeTools->topLevelItem(i))) break;
    }
}

std::optional<db::ToolDefinition> ToolDatabaseDialog::selectedTool() const {
    return m_selectedTool;
}

void ToolDatabaseDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    // Main Splitter
    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // Left Container: Tree
    auto* leftContainer = new QWidget(this);
    auto* leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);

    auto* lblTree = new QLabel(tr("Tools & Groups"), leftContainer);
    QFont titleFont = lblTree->font();
    titleFont.setBold(true);
    lblTree->setFont(titleFont);
    leftLayout->addWidget(lblTree);

    m_treeTools = new QTreeWidget(leftContainer);
    m_treeTools->setHeaderHidden(true);
    m_treeTools->setAnimated(true);
    m_treeTools->setIconSize(QSize(20, 20));
    leftLayout->addWidget(m_treeTools);

    splitter->addWidget(leftContainer);

    // Right Container: Details & Operations
    auto* rightContainer = new QWidget(this);
    auto* rightLayout = new QHBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(10);

    // Detail browser
    auto* detailBox = new QVBoxLayout();
    detailBox->setContentsMargins(0, 0, 0, 0);
    detailBox->setSpacing(6);

    auto* lblDetails = new QLabel(tr("Tool / Group Description"), rightContainer);
    lblDetails->setFont(titleFont);
    detailBox->addWidget(lblDetails);

    m_txtDetails = new QTextBrowser(rightContainer);
    m_txtDetails->setOpenExternalLinks(false);
    detailBox->addWidget(m_txtDetails);

    rightLayout->addLayout(detailBox, 1);

    // Right action buttons
    auto* actionsLayout = new QVBoxLayout();
    actionsLayout->setContentsMargins(0, 24, 0, 0);
    actionsLayout->setSpacing(8);

    m_btnEdit = new QPushButton(tr("Edit..."), rightContainer);
    m_btnDelete = new QPushButton(tr("Delete"), rightContainer);
    m_btnCopy = new QPushButton(tr("Copy"), rightContainer);

    m_btnAddTool = new QPushButton(tr("+ Tool..."), rightContainer);
    m_btnAddGroup = new QPushButton(tr("+ Group..."), rightContainer);

    m_btnEdit->setEnabled(false);
    m_btnDelete->setEnabled(false);
    m_btnCopy->setEnabled(false);

    actionsLayout->addWidget(m_btnEdit);
    actionsLayout->addWidget(m_btnDelete);
    actionsLayout->addWidget(m_btnCopy);
    actionsLayout->addSpacing(16);
    actionsLayout->addWidget(m_btnAddTool);
    actionsLayout->addWidget(m_btnAddGroup);
    actionsLayout->addStretch();

    rightLayout->addLayout(actionsLayout);
    splitter->addWidget(rightContainer);

    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 5);
    mainLayout->addWidget(splitter, 1);

    // Bottom Bar
    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(10);

    m_btnImport = new QPushButton(tr("Import..."), this);
    m_btnExport = new QPushButton(tr("Save Copy..."), this);

    m_btnSelect = new QPushButton(tr("OK"), this);
    m_btnSelect->setDefault(true);
    m_btnSelect->setObjectName(QStringLiteral("PrimaryAction"));
    m_btnCancel = new QPushButton(tr("Cancel"), this);

    bottomLayout->addWidget(m_btnImport);
    bottomLayout->addWidget(m_btnExport);
    bottomLayout->addStretch();
    bottomLayout->addWidget(m_btnSelect);
    bottomLayout->addWidget(m_btnCancel);

    mainLayout->addLayout(bottomLayout);

    // Connect signals
    connect(m_treeTools, &QTreeWidget::itemSelectionChanged,
            this, &ToolDatabaseDialog::onTreeSelectionChanged);
    connect(m_treeTools, &QTreeWidget::itemDoubleClicked,
            this, &ToolDatabaseDialog::onTreeItemDoubleClicked);

    connect(m_btnEdit, &QPushButton::clicked, this, &ToolDatabaseDialog::onEditToolClicked);
    connect(m_btnDelete, &QPushButton::clicked, this, &ToolDatabaseDialog::onDeleteClicked);
    connect(m_btnCopy, &QPushButton::clicked, this, &ToolDatabaseDialog::onCopyToolClicked);
    connect(m_btnAddTool, &QPushButton::clicked, this, &ToolDatabaseDialog::onAddToolClicked);
    connect(m_btnAddGroup, &QPushButton::clicked, this, &ToolDatabaseDialog::onAddGroupClicked);

    connect(m_btnImport, &QPushButton::clicked, this, &ToolDatabaseDialog::onImportClicked);
    connect(m_btnExport, &QPushButton::clicked, this, &ToolDatabaseDialog::onExportClicked);
    connect(m_btnSelect, &QPushButton::clicked, this, &ToolDatabaseDialog::onSelectClicked);
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* shortcutDel = new QShortcut(QKeySequence::Delete, this);
    connect(shortcutDel, &QShortcut::activated, this, &ToolDatabaseDialog::onDeleteClicked);
}

void ToolDatabaseDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete) {
        onDeleteClicked();
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

QIcon ToolDatabaseDialog::iconForToolType(db::ToolType type) const {
    switch (type) {
        case db::ToolType::EndMill:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_end_mill.svg"), m_isLight);
        case db::ToolType::BallNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_ball_nose.svg"), m_isLight);
        case db::ToolType::TaperedBallNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_tapered_ball_nose.svg"), m_isLight);
        case db::ToolType::VBit:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_vbit.svg"), m_isLight);
        case db::ToolType::Engraving:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_engraving.svg"), m_isLight);
        case db::ToolType::BullNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_bull_nose.svg"), m_isLight);
        case db::ToolType::Drill:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_drill.svg"), m_isLight);
        case db::ToolType::Roundover:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_roundover.svg"), m_isLight);
        case db::ToolType::FormTool:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_form.svg"), m_isLight);
    }
    return QIcon();
}

void ToolDatabaseDialog::rebuildTree() {
    int prevToolId = m_selectedTool ? m_selectedTool->id : 0;
    m_treeTools->clear();

    auto* rootItem = new QTreeWidgetItem(m_treeTools);
    rootItem->setText(0, tr("Tools & Groups"));
    rootItem->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirHomeIcon));
    rootItem->setExpanded(true);

    // 1. Create standard physical tool type folders
    auto* itemEndMill = new QTreeWidgetItem(rootItem);
    itemEndMill->setText(0, tr("End Mills"));
    itemEndMill->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemEndMill->setData(0, Qt::UserRole, -1);

    auto* itemBallNose = new QTreeWidgetItem(rootItem);
    itemBallNose->setText(0, tr("Ball Nose"));
    itemBallNose->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemBallNose->setData(0, Qt::UserRole, -1);

    auto* itemTaperedBall = new QTreeWidgetItem(rootItem);
    itemTaperedBall->setText(0, tr("Tapered Ball Nose"));
    itemTaperedBall->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemTaperedBall->setData(0, Qt::UserRole, -1);

    auto* itemVBit = new QTreeWidgetItem(rootItem);
    itemVBit->setText(0, tr("V-Bits / Conical"));
    itemVBit->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemVBit->setData(0, Qt::UserRole, -1);

    auto* itemEngraving = new QTreeWidgetItem(rootItem);
    itemEngraving->setText(0, tr("Engraving"));
    itemEngraving->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemEngraving->setData(0, Qt::UserRole, -1);

    auto* itemBullNose = new QTreeWidgetItem(rootItem);
    itemBullNose->setText(0, tr("Bull Nose (Toric)"));
    itemBullNose->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemBullNose->setData(0, Qt::UserRole, -1);

    auto* itemDrill = new QTreeWidgetItem(rootItem);
    itemDrill->setText(0, tr("Drills"));
    itemDrill->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemDrill->setData(0, Qt::UserRole, -1);

    auto* itemRoundover = new QTreeWidgetItem(rootItem);
    itemRoundover->setText(0, tr("Roundover"));
    itemRoundover->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemRoundover->setData(0, Qt::UserRole, -1);

    auto* itemFormTool = new QTreeWidgetItem(rootItem);
    itemFormTool->setText(0, tr("Form Tools"));
    itemFormTool->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    itemFormTool->setData(0, Qt::UserRole, -1);

    // 2. Create custom operator groups
    std::vector<std::string> customGroups = m_db->getCustomGroups();
    for (const auto& grp : customGroups) {
        if (!grp.empty()) {
            auto* grpItem = new QTreeWidgetItem(rootItem);
            grpItem->setText(0, QString::fromStdString(grp));
            grpItem->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
            grpItem->setData(0, Qt::UserRole, -1);
            grpItem->setData(0, Qt::UserRole + 1, QString::fromStdString(grp));
        }
    }

    // 3. Populate tools
    std::vector<db::ToolDefinition> tools = m_db->getAllTools();
    QTreeWidgetItem* targetToSelect = nullptr;

    for (const auto& t : tools) {
        QTreeWidgetItem* parentFolder = nullptr;

        if (!t.groupName.empty()) {
            parentFolder = findOrCreateGroupItem(QString::fromStdString(t.groupName));
        } else {
            switch (t.type) {
                case db::ToolType::EndMill:         parentFolder = itemEndMill; break;
                case db::ToolType::BallNose:        parentFolder = itemBallNose; break;
                case db::ToolType::TaperedBallNose: parentFolder = itemTaperedBall; break;
                case db::ToolType::VBit:            parentFolder = itemVBit; break;
                case db::ToolType::Engraving:       parentFolder = itemEngraving; break;
                case db::ToolType::BullNose:        parentFolder = itemBullNose; break;
                case db::ToolType::Drill:           parentFolder = itemDrill; break;
                case db::ToolType::Roundover:       parentFolder = itemRoundover; break;
                case db::ToolType::FormTool:        parentFolder = itemFormTool; break;
            }
        }

        if (!parentFolder) parentFolder = rootItem;

        auto* toolItem = new QTreeWidgetItem(parentFolder);
        toolItem->setText(0, QString::fromStdString(t.name));
        toolItem->setIcon(0, iconForToolType(t.type));
        toolItem->setData(0, Qt::UserRole, t.id);

        if (t.id == prevToolId) {
            targetToSelect = toolItem;
        }
    }

    // Expand all category folders
    itemEndMill->setExpanded(true);
    itemBallNose->setExpanded(true);
    itemTaperedBall->setExpanded(true);
    itemVBit->setExpanded(true);
    itemEngraving->setExpanded(true);
    itemBullNose->setExpanded(true);
    itemDrill->setExpanded(true);
    itemRoundover->setExpanded(true);
    itemFormTool->setExpanded(true);

    for (int i = 0; i < rootItem->childCount(); ++i) {
        rootItem->child(i)->setExpanded(true);
    }

    if (targetToSelect) {
        m_treeTools->setCurrentItem(targetToSelect);
    } else if (itemEndMill->childCount() > 0) {
        m_treeTools->setCurrentItem(itemEndMill->child(0));
    }
}

QTreeWidgetItem* ToolDatabaseDialog::findOrCreateGroupItem(const QString& groupName) {
    if (m_treeTools->topLevelItemCount() == 0) return nullptr;
    auto* rootItem = m_treeTools->topLevelItem(0);

    for (int i = 0; i < rootItem->childCount(); ++i) {
        auto* child = rootItem->child(i);
        if (child->text(0).compare(groupName, Qt::CaseInsensitive) == 0) {
            return child;
        }
    }

    auto* newGrp = new QTreeWidgetItem(rootItem);
    newGrp->setText(0, groupName);
    newGrp->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    newGrp->setData(0, Qt::UserRole, -1);
    newGrp->setData(0, Qt::UserRole + 1, groupName);
    newGrp->setExpanded(true);
    return newGrp;
}

void ToolDatabaseDialog::onTreeSelectionChanged() {
    auto* item = m_treeTools->currentItem();
    updateDetailsPanel(item);
}

void ToolDatabaseDialog::updateDetailsPanel(QTreeWidgetItem* item) {
    if (!item) {
        m_txtDetails->clear();
        m_btnEdit->setEnabled(false);
        m_btnDelete->setEnabled(false);
        m_btnCopy->setEnabled(false);
        m_selectedTool = std::nullopt;
        return;
    }

    int toolId = item->data(0, Qt::UserRole).toInt();

    if (toolId > 0) {
        auto optTool = m_db->getToolById(toolId);
        if (optTool) {
            m_selectedTool = optTool;
            const auto& t = *optTool;

            m_btnEdit->setEnabled(true);
            m_btnDelete->setEnabled(true);
            m_btnCopy->setEnabled(true);

            static const char* kTypeNames[] = {
                "End Mill", "Ball Nose", "V-Bit (Conical)", "Engraving", "Bull Nose", "Drill", "Tapered Ball Nose", "Roundover", "Form Tool"
            };
            const char* typeStr = kTypeNames[std::clamp(static_cast<int>(t.type), 0, 8)];

            const QString textColor = m_isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7");
            const QString titleColor = m_isLight ? QStringLiteral("#D97724") : QStringLiteral("#00E1FF");
            const QString labelColor = m_isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA");
            const QString borderColor = m_isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#3F3F46");

            const auto& prefs = core::AppSettings::instance();
            const core::Unit u = prefs.data().displayUnit;
            const int lenDec = core::AppSettings::decimalsForUnit(u);
            const int rateDec = (u == core::Unit::Inches) ? 2 : 0;
            const QString lenSfx = core::AppSettings::suffixForUnit(u);
            const QString rateSfx = core::AppSettings::rateSuffixForUnit(u);
            auto fmtLen = [&](double mm) { return QString::number(core::AppSettings::mmToUnit(mm, u), 'f', lenDec) + lenSfx; };
            auto fmtRate = [&](double mmMin) { return QString::number(core::AppSettings::mmToUnit(mmMin, u), 'f', rateDec) + rateSfx; };

            QString html = QStringLiteral(
                "<div style='font-family: sans-serif; font-size: 13px; color: %1; line-height: 1.5;'>"
                "<h3 style='color: %2; margin-bottom: 4px;'>%3</h3>"
                "<table cellpadding='4' cellspacing='0' style='width: 100%; border-collapse: collapse;'>"
                "<tr><td style='color: %4;'>Type:</td><td><b>%5</b> (No. %6)</td></tr>"
                "<tr><td style='color: %4;'>Group:</td><td>%7</td></tr>"
                "<tr><td style='color: %4;'>Material:</td><td>%8</td></tr>"
                "<tr style='border-top: 1px solid %9;'><td style='color: %4;'>Diameter (D):</td><td><b>%10</b></td></tr>"
                "<tr><td style='color: %4;'>Stepdown (Z):</td><td>%11</td></tr>"
                "<tr><td style='color: %4;'>Stepover:</td><td>%12 (%13%)</td></tr>"
                "<tr style='border-top: 1px solid %9;'><td style='color: %4;'>Spindle Speed:</td><td><b>%14 RPM</b></td></tr>"
                "<tr><td style='color: %4;'>Feed Rate:</td><td>%15</td></tr>"
                "<tr><td style='color: %4;'>Plunge Rate:</td><td>%16</td></tr>"
            ).arg(textColor)
             .arg(titleColor)
             .arg(QString::fromStdString(t.name))
             .arg(labelColor)
             .arg(QLatin1String(typeStr))
             .arg(t.toolNumber)
             .arg(t.groupName.empty() ? QStringLiteral("<i>(None)</i>") : QString::fromStdString(t.groupName))
             .arg(QString::fromStdString(t.material))
             .arg(borderColor)
             .arg(fmtLen(t.diameter))
             .arg(fmtLen(t.stepdown))
             .arg(fmtLen(t.stepover))
             .arg(t.stepoverPercent(), 0, 'f', 1)
             .arg(t.spindleSpeed, 0, 'f', 0)
             .arg(fmtRate(t.feedRate))
             .arg(fmtRate(t.plungeRate));

            if (t.type == db::ToolType::VBit || t.type == db::ToolType::Engraving) {
                html += QStringLiteral("<tr><td style='color: %1;'>V-Angle:</td><td>%2°</td></tr>"
                                       "<tr><td style='color: %1;'>Tip Diameter:</td><td>%3</td></tr>"
                                       "<tr><td style='color: %1;'>V-Cut Height:</td><td>%4</td></tr>")
                    .arg(labelColor)
                    .arg(t.vAngle, 0, 'f', 1)
                    .arg(fmtLen(t.effectiveTipDiameter()))
                    .arg(fmtLen(t.effectiveVConeHeight()));
            } else if (t.type == db::ToolType::BullNose) {
                html += QStringLiteral("<tr><td style='color: %1;'>Corner Radius:</td><td>%2</td></tr>")
                    .arg(labelColor)
                    .arg(fmtLen(t.cornerRadius));
            } else if (t.type == db::ToolType::TaperedBallNose) {
                html += QStringLiteral("<tr><td style='color: %1;'>Tip Radius (R):</td><td>%2</td></tr>"
                                       "<tr><td style='color: %1;'>Taper Half-Angle:</td><td>%3°</td></tr>")
                    .arg(labelColor)
                    .arg(fmtLen(t.cornerRadius))
                    .arg(t.vAngle, 0, 'f', 1);
                if (t.fluteLength > 0.0) {
                    html += QStringLiteral("<tr><td style='color: %1;'>Flute Length:</td><td>%2</td></tr>")
                        .arg(labelColor)
                        .arg(fmtLen(t.fluteLength));
                }
            } else if (t.type == db::ToolType::Roundover) {
                html += QStringLiteral("<tr><td style='color: %1;'>Corner Radius (R):</td><td>%2</td></tr>"
                                       "<tr><td style='color: %1;'>Tip Diameter:</td><td>%3</td></tr>"
                                       "<tr><td style='color: %1;'>Cut Height (H):</td><td>%4</td></tr>")
                    .arg(labelColor)
                    .arg(fmtLen(t.cornerRadius))
                    .arg(fmtLen(t.tipDiameter))
                    .arg(fmtLen(t.cutHeight > 0.0 ? t.cutHeight : t.cornerRadius));
            } else if (t.type == db::ToolType::FormTool) {
                html += QStringLiteral("<tr><td style='color: %1;'>Tip Diameter:</td><td>%2</td></tr>"
                                       "<tr><td style='color: %1;'>Cut Height (H):</td><td>%3</td></tr>"
                                       "<tr><td style='color: %1;'>Profile Nodes:</td><td>%4</td></tr>")
                    .arg(labelColor)
                    .arg(fmtLen(t.tipDiameter))
                    .arg(fmtLen(t.effectiveAutoProfileDepth()))
                    .arg(static_cast<int>(t.formProfile.size()));
            }

            if (!t.notes.empty()) {
                html += QStringLiteral("<tr style='border-top: 1px solid %1;'><td style='color: %2;'>Notes:</td><td><i>%3</i></td></tr>")
                    .arg(borderColor)
                    .arg(labelColor)
                    .arg(QString::fromStdString(t.notes));
            }

            html += QStringLiteral("</table></div>");
            m_txtDetails->setHtml(html);
            return;
        }
    }

    // It's a group or folder
    m_selectedTool = std::nullopt;
    m_btnEdit->setEnabled(false);
    m_btnCopy->setEnabled(false);

    QString customGrpName = item->data(0, Qt::UserRole + 1).toString();
    bool isCustomGroup = !customGrpName.isEmpty();
    m_btnDelete->setEnabled(isCustomGroup);

    int count = item->childCount();
    QString grpName = item->text(0);
    const QString groupTitleColor = m_isLight ? QStringLiteral("#D97724") : QStringLiteral("#FFCA28");
    const QString groupTextColor = m_isLight ? QStringLiteral("#18181B") : QStringLiteral("#CCCCCC");
    const QString groupSubColor = m_isLight ? QStringLiteral("#64748B") : QStringLiteral("#888888");
    m_txtDetails->setHtml(tr(
        "<div style='font-family: sans-serif; font-size: 13px; color: %1;'>"
        "<h3 style='color: %2;'>Group: %3</h3>"
        "<p>Contains <b>%4</b> tools.</p>"
        "<p style='color: %5;'>Click <b>+ Tool...</b> to add a new cutting tool inside this group.</p>"
        "</div>"
    ).arg(groupTextColor).arg(groupTitleColor).arg(grpName).arg(count).arg(groupSubColor));
}

void ToolDatabaseDialog::onTreeItemDoubleClicked(QTreeWidgetItem* item, int /*column*/) {
    if (!item) return;
    int toolId = item->data(0, Qt::UserRole).toInt();
    if (toolId > 0) {
        if (m_pickerMode) {
            onSelectClicked();
        } else {
            onEditToolClicked();
        }
    }
}

void ToolDatabaseDialog::onAddToolClicked() {
    auto groups = m_db->getCustomGroups();
    ToolEditorDialog dlg(this, groups);

    // Pre-populate group if currently selecting a custom group
    auto* item = m_treeTools->currentItem();
    if (item && item->data(0, Qt::UserRole).toInt() <= 0) {
        QString grp = item->data(0, Qt::UserRole + 1).toString();
        if (!grp.isEmpty()) {
            db::ToolDefinition dummy;
            dummy.groupName = grp.toStdString();
            dlg.setTool(dummy);
        }
    }

    if (dlg.exec() == QDialog::Accepted) {
        db::ToolDefinition newTool = dlg.getTool();
        int newId = m_db->addTool(newTool);
        if (newId > 0) {
            m_selectedTool = m_db->getToolById(newId);
            rebuildTree();
        }
    }
}

void ToolDatabaseDialog::onAddGroupClicked() {
    bool ok = false;
    QString groupName = QInputDialog::getText(
        this,
        tr("New Tool Group"),
        tr("Enter custom group name (e.g. 'Lutherie - Frets & Fingerboard'):"),
        QLineEdit::Normal,
        QString(),
        &ok
    );

    if (ok && !groupName.trimmed().isEmpty()) {
        QString trimmedName = groupName.trimmed();
        m_db->addGroup(trimmedName.toStdString());
        rebuildTree();

        if (m_treeTools->topLevelItemCount() > 0) {
            auto* root = m_treeTools->topLevelItem(0);
            for (int i = 0; i < root->childCount(); ++i) {
                auto* child = root->child(i);
                if (child->text(0).compare(trimmedName, Qt::CaseInsensitive) == 0) {
                    m_treeTools->setCurrentItem(child);
                    break;
                }
            }
        }
    }
}

void ToolDatabaseDialog::onEditToolClicked() {
    if (!m_selectedTool) return;
    auto groups = m_db->getCustomGroups();
    ToolEditorDialog dlg(this, groups);
    dlg.setTool(*m_selectedTool);

    if (dlg.exec() == QDialog::Accepted) {
        db::ToolDefinition updated = dlg.getTool();
        m_db->updateTool(updated);
        m_selectedTool = updated;
        rebuildTree();
    }
}

void ToolDatabaseDialog::onDeleteClicked() {
    if (m_selectedTool) {
        auto reply = QMessageBox::question(
            this,
            tr("Confirm Tool Deletion"),
            tr("Are you sure you want to delete '%1' from the tool database?")
                .arg(QString::fromStdString(m_selectedTool->name)),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::Yes) {
            m_db->deleteTool(m_selectedTool->id);
            m_selectedTool = std::nullopt;
            rebuildTree();
        }
        return;
    }

    auto* item = m_treeTools->currentItem();
    if (!item) return;

    QString customGrpName = item->data(0, Qt::UserRole + 1).toString();
    if (!customGrpName.isEmpty()) {
        auto reply = QMessageBox::question(
            this,
            tr("Confirm Group Deletion"),
            tr("Are you sure you want to delete group '%1'? All tools inside this group will also be deleted.")
                .arg(customGrpName),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::Yes) {
            m_db->deleteGroup(customGrpName.toStdString(), true);
            rebuildTree();
        }
    }
}

void ToolDatabaseDialog::onCopyToolClicked() {
    if (!m_selectedTool) return;
    db::ToolDefinition copy = *m_selectedTool;
    copy.id = 0;
    copy.name += " (Copy)";
    int newId = m_db->addTool(copy);
    if (newId > 0) {
        m_selectedTool = m_db->getToolById(newId);
        rebuildTree();
    }
}

void ToolDatabaseDialog::onImportClicked() {
    QString path = QFileDialog::getOpenFileName(
        this,
        tr("Import Tools"),
        QString(),
        tr("JSON (*.json);;All Files (*)")
    );
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Import Error"),
                             tr("Failed to open file for reading."));
        return;
    }

    QByteArray data = file.readAll();
    file.close();

    bool ok = m_db->importFromJson(data.toStdString());
    if (ok) {
        rebuildTree();
        QMessageBox::information(this, tr("Import Successful"),
                                tr("Tool database imported successfully."));
    } else {
        QMessageBox::warning(this, tr("Import Error"),
                             tr("Failed to parse tool database JSON payload."));
    }
}

void ToolDatabaseDialog::onExportClicked() {
    QString path = QFileDialog::getSaveFileName(
        this,
        tr("Save Copy of Tool Database"),
        tr("degmill_tools.json"),
        tr("JSON (*.json);;All Files (*)")
    );
    if (path.isEmpty()) return;

    std::string jsonStr = m_db->exportToJson();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Export Error"),
                             tr("Failed to open file for writing."));
        return;
    }

    file.write(jsonStr.c_str(), static_cast<qint64>(jsonStr.size()));
    file.close();

    QMessageBox::information(this, tr("Export Successful"),
                            tr("Tool database saved to '%1'.").arg(path));
}

void ToolDatabaseDialog::onSelectClicked() {
    if (m_selectedTool) {
        accept();
    } else {
        if (!m_pickerMode) {
            accept();
        } else {
            QMessageBox::information(this, tr("Selection Required"),
                                     tr("Please select a tool from the list."));
        }
    }
}

} // namespace degmill::ui
