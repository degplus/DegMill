// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QString>

namespace degmill::ui {

class MainWindow;

class FileProjectController {
public:
    explicit FileProjectController(MainWindow& mw) : m_mw(mw) {}

    bool maybeSave();
    void onNewProject();
    void onOpenProject();
    void onOpenRecentProject(const QString& filePath);
    void openFileFromShell(const QString& filePath, bool confirmUnsaved);
    void recordRecentProject(const QString& path);
    void updateRecentFilesMenu();
    void clearRecentFiles();
    void onSaveProject();
    void onSaveProjectAs();
    void saveRecoveryDraft();
    void clearRecoveryDraft();
    void checkRecoveryDraft();
    void onImportVectors();
    void onExportVectors();
    void onVectorLibrary();
    void onSaveSelectionToVectorLibrary();
    void onSave3DViewImage();
    void openPrintExportDialog(bool exportPdfDefault);

private:
    MainWindow& m_mw;
};

} // namespace degmill::ui
