#define AppName "Dinamik Ada"
#define AppVersion "1.5.9"
#define AppExeName "DinamikAda.exe"

[Setup]
AppId={{3A0A9855-0A5C-4EA6-A142-71EC2E9721A7}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Dinamik Ada
DefaultDirName={localappdata}\Programs\Dinamik Ada
DefaultGroupName=Dinamik Ada
UninstallDisplayName=Dinamik Ada
UninstallDisplayIcon={app}\{#AppExeName}
SetupIconFile=..\native-port\DinamikAda.ico
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\outputs
OutputBaseFilename=DinamikAda-Kurulum
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
CloseApplications=yes
RestartIfNeededByRun=no
SetupMutex=DinamikAdaSetup
Uninstallable=yes

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"

[Tasks]
Name: "desktopicon"; Description: "Masaüstü kısayolu oluştur"; GroupDescription: "Ek seçenekler:"; Flags: unchecked

[Files]
Source: "..\native-port\{#AppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\ping_targets.json"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\libc++.whl"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\libunwind.whl"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\ayarlar-varsayilan.ini"; DestDir: "{app}"; DestName: "ayarlar-varsayilan.ini"; Flags: ignoreversion
Source: "..\native-port\DinamikAda.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\KULLANIM.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\native-port\LICENSE-MIT-source.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Dinamik Ada"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\DinamikAda.ico"
Name: "{userprograms}\Dinamik Ada Ayarları"; Filename: "{app}\{#AppExeName}"; Parameters: "--settings"; WorkingDir: "{app}"; IconFilename: "{app}\DinamikAda.ico"
Name: "{userdesktop}\Dinamik Ada"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\DinamikAda.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "Dinamik Ada'yı başlat"; Flags: postinstall nowait skipifsilent
