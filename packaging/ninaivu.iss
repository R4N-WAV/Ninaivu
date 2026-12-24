; Ninaivu Windows x64 installer (Inno Setup 6). Built by .github/workflows/build.yml:
;   iscc /DAppVersion=0.3.0 /DBundleDir=<path to NINAIVU.vst3> /DOutDir=<dir> packaging\ninaivu.iss
; Installs the VST3 bundle into the common VST3 folder. Silent install (/VERYSILENT) returns 0 on success and the
; Apps & Features entry carries DisplayVersion, InstallLocation and UninstallString (R4N launcher requirements).
; The AppId is permanent: the launcher's uninstall key is {6DD3E2D4-267A-4BC6-B04C-F56A2DDA196B}_is1.
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BundleDir
  #define BundleDir "..\build\win\VST3\Release\NINAIVU.vst3"
#endif
#ifndef OutDir
  #define OutDir "..\artifacts"
#endif

[Setup]
AppId={{6DD3E2D4-267A-4BC6-B04C-F56A2DDA196B}
AppName=Ninaivu
AppVersion={#AppVersion}
AppVerName=Ninaivu {#AppVersion}
AppPublisher=4 Audio
AppCopyright=© 4 Audio
VersionInfoVersion={#AppVersion}
VersionInfoCompany=4 Audio
VersionInfoDescription=Ninaivu tape delay (VST3) installer
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
UsePreviousAppDir=no
Uninstallable=yes
UninstallDisplayName=Ninaivu {#AppVersion}
CreateUninstallRegKey=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0.17763
OutputDir={#OutDir}
OutputBaseFilename=Ninaivu-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=no

[Files]
Source: "{#BundleDir}\*"; DestDir: "{commoncf64}\VST3\NINAIVU.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

; pictures of the 0.1.0 panel, which an update would otherwise leave behind
[InstallDelete]
Type: files; Name: "{commoncf64}\VST3\NINAIVU.vst3\Contents\Resources\face_single*.png"
Type: files; Name: "{commoncf64}\VST3\NINAIVU.vst3\Contents\Resources\face_dual*.png"
Type: files; Name: "{commoncf64}\VST3\NINAIVU.vst3\Contents\Resources\plate_*.png"

[UninstallDelete]
Type: dirifempty; Name: "{commoncf64}\VST3\NINAIVU.vst3"
