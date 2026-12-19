// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "cam/CamEngine.hpp"
#include "cam/Toolpath.hpp"
#include "db/ToolDatabase.hpp"
#include <QString>
#include <utility>
#include <vector>

namespace degmill::ui {

class MainWindow;

class CamUiController {
public:
    explicit CamUiController(MainWindow& mw) : m_mw(mw) {}

    void showProfileToolpathPanel(int editingToolpathId = 0);
    void showPocketToolpathPanel(int editingToolpathId = 0);
    void showVCarveToolpathPanel(int editingToolpathId = 0);
    void showDrillingToolpathPanel(int editingToolpathId = 0);
    void showReliefToolpathPanel(int editingToolpathId = 0);
    void showZLevelRoughingToolpathPanel(int editingToolpathId = 0);
    void showFeatureMachiningToolpathPanel(int editingToolpathId = 0);
    void showRoundoverToolpathPanel(int editingToolpathId = 0);
    void onToolpathPanelClosed();
    void onEditToolpath(int id);
    [[nodiscard]] QString getUniqueToolpathName(const QString& baseName, int excludeId = 0) const;

    void onCalculateProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculatePocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterPocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onRefreshVCarveWidthDepth();
    void onCalculateVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);

    void onToolpathVisibilityChanged(int id, bool visible);
    void onToolpathDeleted(int id);
    void onToolpathsReordered(const std::vector<int>& ids);
    void markToolpathsOutdated(bool vectorsChanged, bool reliefChanged);
    bool recalculateToolpathsByIds(const std::vector<int>& ids,
                                   std::vector<cam::Toolpath>& outUpdated,
                                   QString* outError = nullptr);
    void finalizeToolpathUpdate(int targetTpId);
    void syncSaveToolpathsDialog();
    void showLegacyToolpathInfoDialog(const cam::Toolpath& tp);
    void onAutoFillFromLegacyReference(cam::ToolpathStrategy targetStrategy, const cam::Toolpath& legacyTp);
    void applyLinkedVectorSelection(const std::vector<std::pair<size_t, size_t>>& refs,
                                    bool switchTo2DTab);
    void selectVectorRefsInViewport(const std::vector<std::pair<size_t, size_t>>& refs);
    void onSaveToolpathsRequested();
    void onToolpathSummaryRequested(int toolpathId = -1);
    void onSaveToolpathsTemplate();
    void onLoadToolpathTemplate();
    void onRecalculateSelectedToolpath();
    void onBatchCalculateToolpaths();

    void setupSimulationUI();
    void updateSimulationStateUI();
    bool ensureSimulationBlock();
    void onSimulateToolpath(bool animated);
    void onSimulateAllToolpaths();
    void onSimulateSelectToolpaths();
    void onResetSimulation();
    void onDeleteSimulation();
    void onCreateReliefFromSimulation();
    void onDeleteWasteMaterial();
    void onWasteMaterialClicked(double worldX, double worldY);

private:
    bool runFastSimulationBatch(const QString& progressTitle,
                                const std::vector<const cam::Toolpath*>& toolpaths);

    MainWindow& m_mw;
};

} // namespace degmill::ui
