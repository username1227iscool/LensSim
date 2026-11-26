; Inno Setup script (https://jrsoftware.org/isinfo.php). Stage 8.
; Build the Dist configuration first:  msbuild LensSimulator.sln /p:Configuration=Dist
; Then compile this script in the Inno Setup IDE (or: ISCC installer\LensSimulator.iss)
#define AppName "Lens Simulator"
#define AppVersion "0.1.0"
#define BuildDir "..\bin\Dist-windows-x86_64\LensApp"

[Setup]
AppName={#AppName}
AppVersion={#AppVersion}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
OutputDir=..\bin\installer
OutputBaseFilename=LensSimulator-Setup-{#AppVersion}
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes

[Files]
Source: "{#BuildDir}\LensSimulator.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\assets\*"; DestDir: "{app}\assets"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\LensSimulator.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\LensSimulator.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked
