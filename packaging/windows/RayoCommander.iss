; RayoCommander installer script (Inno Setup 6)
; Builds from the self-contained deploy output in build\deploy\windows (app exe + Qt
; runtime DLLs + app-local VC++ redistributable DLLs from windeployqt, see
; docs/packaging.md for the exact build steps that produce it).

#define MyAppName "RayoCommander"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Fernando Erazo"
#define MyAppURL "https://github.com/xev777/RayoCommander"
#define MyAppExeName "RayoCommander.exe"

[Setup]
AppId={{8856FE81-FF8A-4996-893D-378FBF14DDA6}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppCopyright=Copyright (C) 2026 Fernando Erazo (GPLv3)
VersionInfoCompany={#MyAppPublisher}
VersionInfoCopyright=Copyright (C) 2026 Fernando Erazo
VersionInfoDescription=RayoCommander - instalador
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={localappdata}\Programs\RayoCommander
DefaultGroupName=RayoCommander
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\..\installer_output
OutputBaseFilename=RayoCommander-Setup
SetupIconFile=..\..\assets\RayoCommander.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\..\LICENSE

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear un acceso directo en el escritorio"; GroupDescription: "Accesos directos adicionales:"; Flags: unchecked

[Files]
Source: "..\..\build\deploy\windows\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\RayoCommander"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Desinstalar RayoCommander"; Filename: "{uninstallexe}"
Name: "{autodesktop}\RayoCommander"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Iniciar RayoCommander ahora"; Flags: nowait postinstall skipifsilent

; (No [UninstallDelete] of {app}: the user may have installed into a folder that holds their own files;
; Inno removes exactly what it installed.)
