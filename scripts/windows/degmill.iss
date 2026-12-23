; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 DegPlus

#ifndef MyAppVersion
  #define MyAppVersion "1.0.1"
#endif
#ifndef StageDir
  #error "StageDir must be passed via /DStageDir=..."
#endif
#ifndef RepoRoot
  #error "RepoRoot must be passed via /DRepoRoot=..."
#endif
#ifndef OutputDir
  #define OutputDir RepoRoot + "\dist"
#endif

[Setup]
AppId={{8C7B6E3A-4A5E-4F9C-9D87-6B8E5C4A1D10}
AppName=DegMill
AppVersion={#MyAppVersion}
AppVerName=DegMill {#MyAppVersion}
AppPublisher=DegPlus
AppPublisherURL=https://degplus.github.io/DegMill/
AppSupportURL=https://github.com/degplus/DegMill/issues
AppUpdatesURL=https://github.com/degplus/DegMill/releases/latest
DefaultDirName={autopf}\DegMill
DefaultGroupName=DegMill
AllowNoIcons=yes
LicenseFile={#RepoRoot}\LICENSE
InfoBeforeFile={#RepoRoot}\docs\packaging\CNC_SAFETY.txt
OutputDir={#OutputDir}
OutputBaseFilename=DegMill-{#MyAppVersion}-windows-x64-setup
SetupIconFile={#RepoRoot}\resources\branding\degmill.ico
UninstallDisplayIcon={app}\DegMill.exe
UninstallDisplayName=DegMill {#MyAppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ChangesAssociations=yes
DisableProgramGroupPage=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "assocdeg"; Description: "Associate .deg project files with DegMill"; GroupDescription: "File associations"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\DegMill"; Filename: "{app}\DegMill.exe"
Name: "{group}\CNC Safety Notice"; Filename: "{app}\CNC_SAFETY.txt"
Name: "{group}\Uninstall DegMill"; Filename: "{uninstallexe}"
Name: "{autodesktop}\DegMill"; Filename: "{app}\DegMill.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.deg"; ValueType: string; ValueName: ""; ValueData: "DegMill.Project"; Flags: uninsdeletevalue; Tasks: assocdeg
Root: HKA; Subkey: "Software\Classes\DegMill.Project"; ValueType: string; ValueName: ""; ValueData: "DegMill CAD/CAM Project"; Flags: uninsdeletekey; Tasks: assocdeg
Root: HKA; Subkey: "Software\Classes\DegMill.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{app}\DegMill.exe"",0"; Tasks: assocdeg
Root: HKA; Subkey: "Software\Classes\DegMill.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\DegMill.exe"" ""%1"""; Tasks: assocdeg

[Run]
Filename: "{app}\DegMill.exe"; Description: "{cm:LaunchProgram,DegMill}"; Flags: nowait postinstall skipifsilent
