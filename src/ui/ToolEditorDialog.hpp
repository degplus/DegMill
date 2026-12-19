// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QTextEdit>
#include <QLabel>
#include <vector>
#include <string>

#include "db/ToolDatabase.hpp"
#include "core/AppSettings.hpp"

namespace degmill::ui {

/**
 * @brief Schematic 2D rendering widget illustrating the selected tool and its dimensions.
 */
class ToolSchematicWidget : public QWidget {
    Q_OBJECT

public:
    explicit ToolSchematicWidget(QWidget* parent = nullptr);

    void setToolType(db::ToolType type);
    void setDiameter(double diameter);
    void setVAngle(double angle);
    void setCornerRadius(double radius);
    void setTipDiameter(double tipDiameter);
    void setCutHeight(double cutHeight);
    void setFormProfile(const std::vector<db::FormProfileNode>& profile);
    void setStepdown(double stepdown);
    void setDisplayUnit(core::Unit unit);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    core::Unit m_unit{core::Unit::Millimeters};
    db::ToolType m_type{db::ToolType::EndMill};
    double m_diameter{6.0};
    double m_vAngle{60.0};
    double m_cornerRadius{0.0};
    double m_tipDiameter{0.0};
    double m_cutHeight{0.0};
    std::vector<db::FormProfileNode> m_formProfile;
    double m_stepdown{3.0};
};

/**
 * @brief Modal dialog to create or edit a CNC cutting tool definition.
 * Tool creation / editor dialog.
 */
class ToolEditorDialog : public QDialog {
    Q_OBJECT

public:
    explicit ToolEditorDialog(QWidget* parent = nullptr,
                              const std::vector<std::string>& existingGroups = {});

    void setTool(const db::ToolDefinition& tool);
    [[nodiscard]] db::ToolDefinition getTool() const;

private slots:
    void onToolTypeChanged(int index);
    void onDiameterChanged(double val);
    void onStepoverMmChanged(double val);
    void onStepoverPctChanged(double val);
    void onVAngleChanged(double val);
    void onCornerRadiusChanged(double val);
    void onTipDiameterChanged(double val);
    void onCutHeightChanged(double val);
    void onStepdownChanged(double val);
    void onFluteLengthChanged(double val);
    void onValidateAndAccept();

private:
    void setupUi(const std::vector<std::string>& existingGroups);
    void updateTypeSpecificFields();
    void syncFluteLengthFromGeometry();
    void syncAngleFromFluteLength();

    int m_toolId{0};
    core::Unit m_unit{core::Unit::Millimeters};
    bool m_syncingStepover{false};
    bool m_syncingConeGeometry{false};
    std::vector<db::FormProfileNode> m_formProfile;

    // Form inputs
    QLineEdit*           m_txtName{nullptr};
    QComboBox*           m_cmbType{nullptr};
    QSpinBox*            m_spnToolNumber{nullptr};
    QComboBox*           m_cmbGroup{nullptr};
    QComboBox*           m_cmbMaterial{nullptr};
    QTextEdit*           m_txtNotes{nullptr};

    // Schematic Widget
    ToolSchematicWidget* m_schematicWidget{nullptr};

    // Geometry fields
    QDoubleSpinBox*      m_spnDiameter{nullptr};
    QDoubleSpinBox*      m_spnStepdown{nullptr};
    QLabel*              m_lblVAngle{nullptr};
    QDoubleSpinBox*      m_spnVAngle{nullptr};
    QLabel*              m_lblCornerRadius{nullptr};
    QDoubleSpinBox*      m_spnCornerRadius{nullptr};
    QLabel*              m_lblTipDiameter{nullptr};
    QDoubleSpinBox*      m_spnTipDiameter{nullptr};
    QLabel*              m_lblCutHeight{nullptr};
    QDoubleSpinBox*      m_spnCutHeight{nullptr};

    // Cutting fields
    QDoubleSpinBox*      m_spnStepoverMm{nullptr};
    QDoubleSpinBox*      m_spnStepoverPct{nullptr};
    QSpinBox*            m_spnSpindleSpeed{nullptr};
    QDoubleSpinBox*      m_spnFeedRate{nullptr};
    QDoubleSpinBox*      m_spnPlungeRate{nullptr};

    // Tool assembly & holder fields (Optional)
    QComboBox*           m_cmbHolderType{nullptr};
    QDoubleSpinBox*      m_spnFluteLength{nullptr};
    QDoubleSpinBox*      m_spnStickout{nullptr};
    QDoubleSpinBox*      m_spnHolderDia{nullptr};
};

} // namespace degmill::ui
