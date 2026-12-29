; SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
; SPDX-License-Identifier: Apache-2.0
; Inno Setup: the installer of the desktop app (windows.sh). It installs for one user and needs no administrator.
[Setup]
AppId={{C327AE4A-C1A1-433F-A492-63D5DCCBC0AF}
AppName=OpenANC Designer
AppVersion={#Version}
AppPublisher=NiceMatrix Technologies Inc.
AppPublisherURL=https://github.com/NiceMatrix-Technologies/ohacp
DefaultDirName={autopf}\OpenANC Designer
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputBaseFilename=OpenANC-Designer-{#Version}-windows-x64
SetupIconFile=..\app\windows\runner\resources\app_icon.ico
UninstallDisplayIcon={app}\openanc_designer.exe
WizardStyle=modern
SolidCompression=yes
ShowLanguageDialog=auto

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[InstallDelete]
; What an earlier version had and this one has not.
Type: filesandordirs; Name: "{app}\programs"
Type: filesandordirs; Name: "{app}\licenses"

[Files]
Source: "{#App}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\OpenANC Designer"; Filename: "{app}\openanc_designer.exe"
Name: "{autodesktop}\OpenANC Designer"; Filename: "{app}\openanc_designer.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\openanc_designer.exe"; Description: "{cm:LaunchProgram,OpenANC Designer}"; Flags: nowait postinstall skipifsilent
