// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QPushButton>
#include <QScrollArea>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QListWidget>

#include "core/Types.hpp"
#include "core/AppSettings.hpp"
#include "ui/UnitSpinHelper.hpp"
#include "cam/CamEngine.hpp"
#include "cam/Toolpath.hpp"
#include "db/ToolDatabase.hpp"

namespace degmill::ui {

class ToolpathSettingsDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ToolpathSettingsDock(QWidget* parent = nullptr);
    ~ToolpathSettingsDock() override = default;

    [[nodiscard]] QSize sizeHint() const override { return QSize(330, 700); }
    [[nodiscard]] QSize minimumSizeHint() const override { return QSize(140, 400); }

    void setStockMaterial(const core::StockMaterial& stock);
    void resetToDefaults();
    void applyDefaultClearanceFromSettings(bool forceReset = false);
    void loadFromToolpath(const cam::Toolpath& tp);
    void loadFromPocketToolpath(const cam::Toolpath& tp);
    void loadFromVCarveToolpath(const cam::Toolpath& tp);
    void loadFromDrillingToolpath(const cam::Toolpath& tp);
    void loadFromReliefToolpath(const cam::Toolpath& tp);
    void loadFromRoughingToolpath(const cam::Toolpath& tp);
    void loadFromFeatureToolpath(const cam::Toolpath& tp);
    void loadFromRoundoverToolpath(const cam::Toolpath& tp);
    bool applyLegacyAutoFill(cam::ToolpathStrategy targetStrategy,
                             const cam::Toolpath& legacyTp,
                             const QString& suggestedUniqueName,
                             const std::vector<db::ToolDefinition>* dbToolsOverride = nullptr,
                             db::ToolDefinition* outMatchedDbTool = nullptr);
    void setStrategyMode(cam::ToolpathStrategy strategy);
    [[nodiscard]] cam::ToolpathStrategy activeStrategy() const noexcept { return m_strategy; }
    [[nodiscard]] int editingToolpathId() const noexcept { return m_editingId; }
    [[nodiscard]] QString originalName() const noexcept { return m_originalName; }
    [[nodiscard]] bool hasTool() const noexcept { return m_hasTool; }
    [[nodiscard]] db::ToolDefinition currentTool() const;
    [[nodiscard]] cam::ProfileParams collectParams() const;
    [[nodiscard]] cam::PocketParams  collectPocketParams() const;
    [[nodiscard]] cam::VCarveParams  collectVCarveParams() const;
    [[nodiscard]] cam::DrillingParams collectDrillingParams() const;
    [[nodiscard]] cam::Relief3DParams collectRelief3DParams() const;
    [[nodiscard]] cam::ZLevelRoughingParams collectRoughingParams() const;
    [[nodiscard]] cam::FeatureMachiningParams collectFeatureParams() const;
    [[nodiscard]] cam::RoundoverParams collectRoundoverParams() const;
    void setReliefStats(double thickness, double zMax, double zMin);
    void calculateRoughingSlices();
    void setAvailableToolpathsForPlunges(const std::vector<cam::Toolpath>& toolpaths);
    void setVCarveWidthAndDepth(double maxWidth, double maxDepth);
    [[nodiscard]] cam::CutSequenceParams collectCutSequenceParams() const;
    void setCutSequenceParams(const cam::CutSequenceParams& seq);
    void onGuideVectorSelected(const core::Polyline& poly);
    void updateTheme(bool isLight);
    void updateDisplayUnits();

signals:
    void calculateProfileRequested(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterRequested(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculatePocketRequested(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterPocketRequested(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateVCarveRequested(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterVCarveRequested(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateDrillingRequested(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterDrillingRequested(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateReliefRequested(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterReliefRequested(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateRoughingRequested(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterRoughingRequested(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateFeatureRequested(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterFeatureRequested(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateRoundoverRequested(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void calculateLaterRoundoverRequested(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void refreshVCarveWidthDepthRequested();
    void materialSetupRequested();
    void editBridgesRequested();
    void autoAddBridgesRequested(int distribution, double value, double length, double thickness, bool is3D, bool onStartPoint);
    void updateBridgesRequested(double length, double thickness, bool is3D);
    void removeAllBridgesRequested();
    void requestSelectGuideVector();
    void closed();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    struct UnitSpinEntry {
        QDoubleSpinBox* spin{nullptr};
        SpinUnitKind kind{SpinUnitKind::CoarseLength};
        double minMm{0.0};
        double maxMm{1000.0};
        double stepMm{1.0};
    };

    void setupUi();
    void updateToolUi(const db::ToolDefinition& tool);
    void registerUnitSpin(QDoubleSpinBox* spin, SpinUnitKind kind, double minMm, double maxMm, double stepMm, double initialMm);
    [[nodiscard]] double readUnitMm(const QDoubleSpinBox* spin) const noexcept;
    void writeUnitMm(QDoubleSpinBox* spin, double valMm, bool blockSignals = false) const;

    core::Unit m_displayUnit{core::Unit::Millimeters};
    std::vector<UnitSpinEntry> m_unitSpins;
    double m_vcarveMaxWidthMm{0.0};
    double m_vcarveMaxDepthMm{0.0};
    double m_roughThicknessMm{0.0};
    double m_roughZMaxMm{0.0};
    double m_roughZMinMm{0.0};

    int m_editingId{0};
    QString m_originalName;
    bool m_hasTool{false};
    db::ToolDefinition m_selectedTool;
    core::StockMaterial m_stock;
    cam::ToolpathStrategy m_strategy{cam::ToolpathStrategy::Profile2D};
    class DockTitleBarWidget* m_titleBarWidget{nullptr};

    // Profile Side & Vector Association
    QWidget*        m_profileSectionHeader{nullptr};
    QWidget*        m_profileBodySide{nullptr};
    QComboBox*      m_comboSide{nullptr};
    QDoubleSpinBox* m_spinAllowance{nullptr};
    QCheckBox*      m_chkSharpCorners{nullptr};
    QCheckBox*      m_chkFinalPassThickness{nullptr};
    QDoubleSpinBox* m_spinFinalPassThickness{nullptr};
    QCheckBox*      m_chkFinalPassAllowance{nullptr};
    QDoubleSpinBox* m_spinFinalPassAllowance{nullptr};
    void            updateProfileUIState();

    // Roundover / Edge Moulding Strategy
    QWidget*        m_roundoverSectionHeader{nullptr};
    QWidget*        m_roundoverBody{nullptr};
    QComboBox*      m_comboRoundoverSide{nullptr};
    QCheckBox*      m_chkRoundoverAutoDepth{nullptr};
    QDoubleSpinBox* m_spinRoundoverTopFillet{nullptr};
    QDoubleSpinBox* m_spinRoundoverAllowance{nullptr};
    QDoubleSpinBox* m_spinRoundoverLeadRadius{nullptr};
    QDoubleSpinBox* m_spinRoundoverLeadOvercut{nullptr};
    QCheckBox*      m_chkRoundoverSharpCorners{nullptr};
    QLabel*         m_lblRoundoverHint{nullptr};
    void            updateRoundoverUIState();

    // Pocket (Area Clearance) Strategy
    QWidget*        m_pocketSectionHeader{nullptr};
    QWidget*        m_pocketBodySide{nullptr};
    QComboBox*      m_comboPocketStrategy{nullptr};
    QWidget*        m_pocketOffsetDetails{nullptr};
    QComboBox*      m_comboPocketDirection{nullptr};
    QComboBox*      m_comboPocketStartPoint{nullptr};
    QWidget*        m_pocketRasterDetails{nullptr};
    QDoubleSpinBox* m_spinPocketRasterAngle{nullptr};
    QCheckBox*      m_chkStayDown{nullptr};
    QCheckBox*      m_chkPocketProfilePass{nullptr};
    QCheckBox*      m_chkPocketProfileFeed{nullptr};
    QDoubleSpinBox* m_spinPocketProfileFeed{nullptr};
    QDoubleSpinBox* m_spinPocketAllowance{nullptr};
    QDoubleSpinBox* m_spinPocketTolerance{nullptr};
    double          m_loadedTrochoidStepoverPercent{20.0};
    double          m_loadedNonCuttingFeed{0.0};
    double          m_loadedHelicalRampRadius{0.0};
    void            updatePocketUIState();

    // 3D Relief Machining
    QWidget*        m_reliefAreaSectionHeader{nullptr};
    QWidget*        m_reliefAreaBody{nullptr};
    QComboBox*      m_comboReliefArea{nullptr};
    QWidget*        m_reliefVectorOptionsContainer{nullptr};
    QRadioButton*   m_radioReliefInsideVector{nullptr};
    QRadioButton*   m_radioReliefOutsideVector{nullptr};
    QButtonGroup*   m_groupReliefVectorSide{nullptr};
    QWidget*        m_reliefBoundaryOffsetContainer{nullptr};
    QDoubleSpinBox* m_spinReliefBoundaryOffset{nullptr};
    QComboBox*      m_comboReliefBoundaryDirection{nullptr};
    QLabel*         m_lblReliefNotice{nullptr};

    QWidget*        m_reliefFinishingSectionHeader{nullptr};
    QWidget*        m_reliefFinishingBody{nullptr};
    QComboBox*      m_comboReliefStrategy{nullptr};
    QWidget*        m_reliefRasterDetails{nullptr};
    QDoubleSpinBox* m_spinReliefRasterAngle{nullptr};
    QWidget*        m_reliefOffsetDetails{nullptr};
    QRadioButton*   m_radioReliefClimb{nullptr};
    QRadioButton*   m_radioReliefConventional{nullptr};
    QRadioButton*   m_radioReliefStartIn{nullptr};
    QRadioButton*   m_radioReliefStartOut{nullptr};
    QButtonGroup*   m_groupReliefCutDir{nullptr};
    QButtonGroup*   m_groupReliefStartFrom{nullptr};
    QCheckBox*      m_chkReliefStayDown{nullptr};
    QDoubleSpinBox* m_spinReliefAllowance{nullptr};
    void            updateReliefUIState();

    // 3D Z-Level Roughing
    QWidget*        m_roughReliefSectionHeader{nullptr};
    QWidget*        m_roughReliefBody{nullptr};
    QLabel*         m_lblRoughReliefThickness{nullptr};
    QLabel*         m_lblRoughReliefZMax{nullptr};
    QLabel*         m_lblRoughReliefZMin{nullptr};

    QWidget*        m_roughAreaSectionHeader{nullptr};
    QWidget*        m_roughAreaBody{nullptr};
    QRadioButton*   m_radioRoughAreaWhole{nullptr};
    QRadioButton*   m_radioRoughAreaVector{nullptr};
    QRadioButton*   m_radioRoughAreaAuto{nullptr};
    QDoubleSpinBox* m_spinRoughAreaOffset{nullptr};

    QWidget*        m_roughLayersSectionHeader{nullptr};
    QWidget*        m_roughLayersBody{nullptr};
    QCheckBox*      m_chkRoughUseModelLimits{nullptr};
    QDoubleSpinBox* m_spinRoughStartZ{nullptr};
    QDoubleSpinBox* m_spinRoughAllowance{nullptr};
    QDoubleSpinBox* m_spinRoughLastZ{nullptr};
    QLabel*         m_lblRoughNumSlices{nullptr};
    QLabel*         m_lblRoughSliceThickness{nullptr};
    QPushButton*    m_btnRoughApplyLayers{nullptr};

    QWidget*        m_roughStrategySectionHeader{nullptr};
    QWidget*        m_roughStrategyBody{nullptr};
    QRadioButton*   m_radioRoughStrategyRaster{nullptr};
    QRadioButton*   m_radioRoughStrategyOffset{nullptr};
    QWidget*        m_roughOffsetDetails{nullptr};
    QRadioButton*   m_radioRoughClimb{nullptr};
    QRadioButton*   m_radioRoughConventional{nullptr};
    QRadioButton*   m_radioRoughStartOut{nullptr};
    QRadioButton*   m_radioRoughStartIn{nullptr};
    QWidget*        m_roughRasterDetails{nullptr};
    QDoubleSpinBox* m_spinRoughRasterAngle{nullptr};
    QRadioButton*   m_radioRoughProfileNone{nullptr};
    QRadioButton*   m_radioRoughProfileFirst{nullptr};
    QRadioButton*   m_radioRoughProfileLast{nullptr};

    QButtonGroup*   m_groupRoughArea{nullptr};
    QButtonGroup*   m_groupRoughStrategy{nullptr};
    QButtonGroup*   m_groupRoughCutDir{nullptr};
    QButtonGroup*   m_groupRoughStartFrom{nullptr};
    QButtonGroup*   m_groupRoughProfilePass{nullptr};

    void            updateRoughingUIState();

    // 3D Feature Machining
    QWidget*        m_featTypeSectionHeader{nullptr};
    QWidget*        m_featTypeBody{nullptr};
    QRadioButton*   m_radioFeatPositive{nullptr};
    QRadioButton*   m_radioFeatNegative{nullptr};
    QRadioButton*   m_radioFeatCenterline{nullptr};
    QButtonGroup*   m_groupFeatureType{nullptr};
    QLabel*         m_lblFeatSize{nullptr};
    QDoubleSpinBox* m_spinFeatSize{nullptr};
    QWidget*        m_featEdgeSection{nullptr};
    QRadioButton*   m_radioFeatTopEdge{nullptr};
    QRadioButton*   m_radioFeatBottomEdge{nullptr};
    QButtonGroup*   m_groupFeatEdgeRef{nullptr};
    QCheckBox*      m_chkFeatSharpenTop{nullptr};
    QCheckBox*      m_chkFeatSharpenBase{nullptr};

    QWidget*        m_featPositiveSectionHeader{nullptr};
    QWidget*        m_featPositiveBody{nullptr};
    QDoubleSpinBox* m_spinFeatAllowance{nullptr};
    QCheckBox*      m_chkFeatClearIslands{nullptr};
    QRadioButton*   m_radioFeatConstAllowance{nullptr};
    QRadioButton*   m_radioFeatOuterLimit{nullptr};
    QButtonGroup*   m_groupFeatPosBoundary{nullptr};

    QWidget*        m_featCutSectionHeader{nullptr};
    QWidget*        m_featCutBody{nullptr};
    QRadioButton*   m_radioFeatProfileOnly{nullptr};
    QRadioButton*   m_radioFeatRoughing{nullptr};
    QButtonGroup*   m_groupFeatCutMode{nullptr};
    QWidget*        m_featRoughStrategyContainer{nullptr};
    QRadioButton*   m_radioFeatRoughOffset{nullptr};
    QRadioButton*   m_radioFeatRoughRaster{nullptr};
    QButtonGroup*   m_groupFeatRoughStrategy{nullptr};
    QDoubleSpinBox* m_spinFeatRasterAngle{nullptr};
    QDoubleSpinBox* m_spinFeatOvercut{nullptr};
    QDoubleSpinBox* m_spinFeatWallAllowance{nullptr};

    QWidget*        m_featZPassesSectionHeader{nullptr};
    QWidget*        m_featZPassesBody{nullptr};
    QCheckBox*      m_chkFeatMultiZ{nullptr};
    QWidget*        m_featMultiZContainer{nullptr};
    QListWidget*    m_listFeatZPasses{nullptr};
    QSpinBox*       m_spinFeatZLayers{nullptr};
    QPushButton*    m_btnFeatZLinear{nullptr};
    QPushButton*    m_btnFeatZAdd{nullptr};
    QPushButton*    m_btnFeatZDelete{nullptr};
    QPushButton*    m_btnFeatZClear{nullptr};
    QDoubleSpinBox* m_spinFeatZEdit{nullptr};
    QPushButton*    m_btnFeatZUpdate{nullptr};

    QWidget*        m_featOptionsSectionHeader{nullptr};
    QWidget*        m_featOptionsBody{nullptr};
    QRadioButton*   m_radioFeatDropTool{nullptr};
    QRadioButton*   m_radioFeatProjectTool{nullptr};
    QButtonGroup*   m_groupFeatProjection{nullptr};
    QComboBox*      m_comboFeatCutDir{nullptr};
    QCheckBox*      m_chkFeatStayDown{nullptr};
    QDoubleSpinBox* m_spinFeatTolerance{nullptr};

    void            updateFeatureUIState();
    void            populateFeatureZListLinear();
    void            syncFeatureZListSorted(const std::vector<double>& depths);
    [[nodiscard]] std::vector<double> currentFeatureZList() const;

    // Depths
    QWidget*        m_cuttingDepthsSectionHeader{nullptr};
    QWidget*        m_cuttingDepthsBody{nullptr};
    QDoubleSpinBox* m_spinStartDepth{nullptr};
    QDoubleSpinBox* m_spinFinishDepth{nullptr};
    QDoubleSpinBox* m_spinTolerance{nullptr};

    // Tool
    QLabel*         m_lblToolName{nullptr};
    QPushButton*    m_btnSelectTool{nullptr};
    QDoubleSpinBox* m_spinStepdown{nullptr};
    QDoubleSpinBox* m_spinStepover{nullptr};
    QDoubleSpinBox* m_spinFeedRate{nullptr};
    QDoubleSpinBox* m_spinPlungeRate{nullptr};
    QDoubleSpinBox* m_spinSpindleRpm{nullptr};
    QSpinBox*       m_spinToolNumber{nullptr};
    QWidget*        m_toolDirectionContainer{nullptr};
    QComboBox*      m_comboDirection{nullptr};
    QWidget*        m_finalPassFeedContainer{nullptr};
    QCheckBox*      m_chkFinalPassFeed{nullptr};
    QDoubleSpinBox* m_spinFinalPassFeed{nullptr};

    // Special moves
    QCheckBox*      m_chkLeadInOut{nullptr};
    QWidget*        m_leadInOutContainer{nullptr};
    QCheckBox*      m_chkLeadInOnly{nullptr};
    QDoubleSpinBox* m_spinLeadDistance{nullptr};
    QDoubleSpinBox* m_spinLeadOvercut{nullptr};
    QRadioButton*   m_radioLeadLinear{nullptr};
    QWidget*        m_leadLinearContainer{nullptr};
    QDoubleSpinBox* m_spinLeadEntryAngle{nullptr};
    QDoubleSpinBox* m_spinLeadExitAngle{nullptr};
    QCheckBox*      m_chkLeadRamp{nullptr};
    QRadioButton*   m_radioLeadCircular{nullptr};
    QWidget*        m_leadCircularContainer{nullptr};
    QDoubleSpinBox* m_spinLeadRadius{nullptr};
    QCheckBox*      m_chkLeadAutoPlacement{nullptr};

    QCheckBox*      m_chkRamping{nullptr};
    QWidget*        m_rampingContainer{nullptr};
    QRadioButton*   m_radioRampSpiral{nullptr};
    QRadioButton*   m_radioRampZigZag{nullptr};
    QRadioButton*   m_radioRampSmooth{nullptr};
    QWidget*        m_rampingFieldsContainer{nullptr};
    QCheckBox*      m_chkRampAngle{nullptr};
    QDoubleSpinBox* m_spinRampAngle{nullptr};
    QCheckBox*      m_chkRampMaxLength{nullptr};
    QDoubleSpinBox* m_spinRampMaxLength{nullptr};
    QCheckBox*      m_chkRampMinLength{nullptr};
    QDoubleSpinBox* m_spinRampMinLength{nullptr};
    QWidget*        m_rampStartHeightRow{nullptr};
    QCheckBox*      m_chkRampStartHeight{nullptr};
    QDoubleSpinBox* m_spinRampStartHeight{nullptr};
    QWidget*        m_rampFeedRow{nullptr};
    QDoubleSpinBox* m_spinRampFeedRate{nullptr};
    void            updateRampingUIState();

    QCheckBox*      m_chkHoldingTabs{nullptr};
    QWidget*        m_holdingTabsContainer{nullptr};
    QRadioButton*   m_radioTabAutoAdd{nullptr};
    QRadioButton*   m_radioTabUpdate{nullptr};
    QComboBox*      m_comboTabDistribution{nullptr};
    QDoubleSpinBox* m_spinTabDistValue{nullptr};
    QLabel*         m_lblTabDistUnits{nullptr};
    QDoubleSpinBox* m_spinTabWidth{nullptr};
    QDoubleSpinBox* m_spinTabThickness{nullptr};
    QLabel*         m_lblTabLenIcon{nullptr};
    QLabel*         m_lblTabThickIcon{nullptr};
    QComboBox*      m_comboTabType{nullptr};
    QLabel*         m_lblTabTypeIcon{nullptr};
    QLabel*         m_lblTabStartIcon{nullptr};
    QCheckBox*      m_chkTabStopAtStart{nullptr};
    QPushButton*    m_btnTabAdd{nullptr};
    QPushButton*    m_btnTabUpdateAll{nullptr};
    QPushButton*    m_btnTabRemoveAll{nullptr};
    QPushButton*    m_btnTabEditManual{nullptr};
    void            updateHoldingTabsUIState();
    void            updateBridgeIcons();

    // Options
    QDoubleSpinBox* m_spinSafeZ{nullptr};
    QDoubleSpinBox* m_spinHomeX{nullptr};
    QDoubleSpinBox* m_spinHomeY{nullptr};
    QDoubleSpinBox* m_spinHomeZ{nullptr};
    QLabel*         m_lblStockThickness{nullptr};
    QPushButton*    m_btnSetupMaterial{nullptr};

    // Footer
    QLineEdit*      m_txtName{nullptr};
    QPushButton*    m_btnCalculateLater{nullptr};
    QPushButton*    m_btnCalculateNow{nullptr};

    // Collapsible sections
    QPushButton*    m_btnToolCollapsible{nullptr};
    QWidget*        m_toolBodyContainer{nullptr};
    void updateToolCollapsibleText();

    QPushButton*    m_btnSpecialCollapsible{nullptr};
    QWidget*        m_specialBodyContainer{nullptr};
    void updateSpecialCollapsibleText();

    QPushButton*    m_btnSafeZCollapsible{nullptr};
    QWidget*        m_safeZBodyContainer{nullptr};
    void updateSafeZCollapsibleText();

    // V-Carve & Width/Depth Information
    QWidget*        m_vcarveDepthContainer{nullptr};
    QCheckBox*      m_chkLimitMaxDepth{nullptr};
    QLabel*         m_lblVCarveMaxDepth{nullptr};
    QDoubleSpinBox* m_spinVCarveMaxDepth{nullptr};
    QWidget*        m_vcarveInfoSectionHeader{nullptr};
    QWidget*        m_vcarveInfoContainer{nullptr};
    QLabel*         m_lblMaxWidthValue{nullptr};
    QLabel*         m_lblMaxDepthValue{nullptr};
    QPushButton*    m_btnRefreshWidthDepth{nullptr};
    void            updateLimitDepthDisplay();

    // Drilling Strategy (Canonical CAD/CAM: Drill Centre of & Peck Drilling)
    QWidget*        m_drillingSectionHeader{nullptr};
    QWidget*        m_drillingBody{nullptr};
    QDoubleSpinBox* m_spinPlungeClearance{nullptr};
    QRadioButton*   m_radioDrillCircVectors{nullptr};
    QWidget*        m_drillCircToleranceContainer{nullptr};
    QDoubleSpinBox* m_spinDrillCircTolerance{nullptr};
    QRadioButton*   m_radioDrillAllVectors{nullptr};
    QRadioButton*   m_radioDrillAllNodes{nullptr};
    QRadioButton*   m_radioDrillToolpathPlunges{nullptr};
    QWidget*        m_drillPlungesContainer{nullptr};
    QComboBox*      m_comboDrillSourceToolpath{nullptr};
    QDoubleSpinBox* m_spinDrillPlungeOffsetZ{nullptr};
    QCheckBox*      m_chkUsePeckDrilling{nullptr};
    QWidget*        m_peckDrillingContainer{nullptr};
    QDoubleSpinBox* m_spinRetractionZ{nullptr};
    void            updateDrillingUIState();

    // Cut Sequence (Canonical CAD/CAM)
    QWidget*        m_cutSequenceSectionHeader{nullptr};
    QWidget*        m_cutSequenceContainer{nullptr};
    QPushButton*    m_btnCutSequenceCollapsible{nullptr};
    QRadioButton*   m_radioSeqAuto{nullptr};
    QComboBox*      m_comboSeqAutoMode{nullptr};
    QRadioButton*   m_radioSeqManual{nullptr};
    QPushButton*    m_btnSeqSelectVector{nullptr};
    QLabel*         m_lblSeqManualStatus{nullptr};
    QCheckBox*      m_chkSeqLockStartPoints{nullptr};
    core::Polyline  m_manualGuidePoly;
    bool            m_isAwaitingGuideVector{false};
    void            updateCutSequenceCollapsibleText();
    void            updateCutSequenceUIState();

    QPushButton*    m_btnMaterialCollapsible{nullptr};
    QWidget*        m_materialBodyContainer{nullptr};
    void updateMaterialCollapsibleText();
    QScrollArea*    m_scrollArea{nullptr};
    bool            m_isLight{false};
};

} // namespace degmill::ui
