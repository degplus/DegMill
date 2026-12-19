// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTextEdit>
#include <QLabel>
#include <QPushButton>
#include <vector>
#include <string>

#include "core/Polyline.hpp"
#include "db/ToolDatabase.hpp"

namespace degmill::ui {

class FormToolPreviewWidget : public QWidget {
    Q_OBJECT

public:
    explicit FormToolPreviewWidget(QWidget* parent = nullptr);

    void setProfileData(const std::vector<db::FormProfileNode>& profile,
                        double tipDiameter,
                        double cutHeight,
                        double outerDiameter,
                        bool valid,
                        const QString& errorText,
                        bool isLight);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<db::FormProfileNode> m_profile;
    double  m_tipDiameter{0.0};
    double  m_cutHeight{0.0};
    double  m_outerDiameter{0.0};
    bool    m_valid{false};
    QString m_errorText;
    bool    m_isLight{false};
};

class FormToolDialog : public QDialog {
    Q_OBJECT

public:
    explicit FormToolDialog(const core::Polyline& sourcePolyline,
                            bool isLightTheme = false,
                            QWidget* parent = nullptr,
                            const std::vector<std::string>& existingGroups = {});

    void applyTheme(bool isLight);

    [[nodiscard]] bool isProfileValid() const noexcept { return m_profileValid; }
    [[nodiscard]] QString validationError() const { return m_validationError; }
    [[nodiscard]] db::ToolDefinition toolDefinition() const;

private slots:
    void onTipDiameterChanged(double val);
    void onValidateAndAccept();

private:
    void setupUi(const std::vector<std::string>& existingGroups);
    void rebuildProfileFromVector();

    core::Polyline                   m_sourcePoly;
    std::vector<db::FormProfileNode> m_extractedNodes;
    double                           m_cutHeight{0.0};
    double                           m_outerDiameter{0.0};
    bool                             m_profileValid{false};
    QString                          m_validationError;
    bool                             m_isLight{false};

    FormToolPreviewWidget* m_previewWidget{nullptr};
    QLineEdit*             m_txtName{nullptr};
    QComboBox*             m_cmbGroup{nullptr};
    QDoubleSpinBox*        m_spnTipDiameter{nullptr};
    QLabel*                m_lblDimsSummary{nullptr};
    QLabel*                m_lblStatusBanner{nullptr};

    QSpinBox*              m_spnToolNumber{nullptr};
    QComboBox*             m_cmbMaterial{nullptr};
    QDoubleSpinBox*        m_spnStepdown{nullptr};
    QDoubleSpinBox*        m_spnStepover{nullptr};
    QDoubleSpinBox*        m_spnFeedRate{nullptr};
    QDoubleSpinBox*        m_spnPlungeRate{nullptr};
    QSpinBox*              m_spnSpindleSpeed{nullptr};
    QTextEdit*             m_txtNotes{nullptr};
    QPushButton*           m_btnSave{nullptr};
};

} // namespace degmill::ui
