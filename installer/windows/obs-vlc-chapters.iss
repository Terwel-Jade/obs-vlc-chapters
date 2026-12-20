; Inno Setup script for the Windows installer (.exe).
; Built by .github/scripts/Package-Windows.ps1 after the CMake install step:
;   ISCC /DAppVersion=x.y.z /DSourceDir=<release\Config> /DOutputDir=<release> /DOutputName=<name>
; Installs into OBS's machine-wide plugin folder (OBS Studio 30+):
;   C:\ProgramData\obs-studio\plugins\obs-vlc-chapters

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\release\RelWithDebInfo"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\release"
#endif
#ifndef OutputName
  #define OutputName "obs-vlc-chapters-windows-x64-Installer"
#endif

[Setup]
AppId={{46CBB810-BA24-40F4-881E-F1986F7B2C9D}
AppName=VLC Chapters for OBS
AppVersion={#AppVersion}
AppVerName=VLC Chapters for OBS {#AppVersion}
AppPublisher=INC Slides
DefaultDirName={commonappdata}\obs-studio\plugins\obs-vlc-chapters
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\..\LICENSE
UninstallDisplayName=VLC Chapters for OBS
; OBS keeps the plugin DLL loaded: ask the user to close OBS before copying.
CloseApplications=force
RestartApplications=no

[Files]
Source: "{#SourceDir}\obs-vlc-chapters\*"; DestDir: "{app}"; Excludes: "*.pdb"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{app}"

[Code]
{ The plugin plays media through the user's own VLC install (64-bit VLC 3.0.x). }
function InitializeSetup(): Boolean;
begin
  Result := True;
  if not RegKeyExists(HKLM64, 'SOFTWARE\VideoLAN\VLC') then
    MsgBox('64-bit VLC media player was not found on this PC.' + #13#10 + #13#10 +
      'VLC Chapters for OBS plays media through VLC, so install 64-bit VLC 3.0 from videolan.org ' +
      'before using the VLC Chapter Player source. Setup will continue.', mbInformation, MB_OK);
end;
