; ClickTheAnimation 安装脚本
; 用 Inno Setup 6 编译：ISCC.exe setup.iss

#define MyAppName "ClickTheAnimation"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "ZUMP"
#define MyAppURL "mailto:2492393454y@gmail.com"
#define MyAppExeName "ClickTheAnimation.exe"
#define MyEditorExeName "EffectEditor.exe"

[Setup]
AppId={{8B3F5A1E-2C6D-4E7A-9B10-D4E2C7A9F1B2}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=ClickTheAnimation-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; 引擎是 MinGW 静态链接的 64 位 exe，设置器是 self-contained，无需额外运行时
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
; 管理员权限安装：让安装程序显示「选择安装位置」页面，用户可自定义安装目录
PrivilegesRequired=admin
; 显式保留目录选择页（防止被 low 权限模式隐式禁用）
DisableDirPage=no

[Languages]
Name: "chinesesimp"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加图标："; Flags: unchecked

[Files]
; 引擎主程序（点击特效本体）
Source: "stage\ClickTheAnimation.exe"; DestDir: "{app}"; Flags: ignoreversion
; 设置器（self-contained 单文件，含 .NET 运行时）
Source: "stage\EffectEditor.exe"; DestDir: "{app}"; Flags: ignoreversion
; 默认配置
Source: "stage\config.ini"; DestDir: "{app}"; Flags: ignoreversion
; 全部特效包
Source: "stage\effects\*"; DestDir: "{app}\effects"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\特效编辑器"; Filename: "{app}\{#MyEditorExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
; 安装完成后询问是否启动引擎
Filename: "{app}\{#MyAppExeName}"; Description: "立即启动 {#MyAppName}"; Flags: nowait postinstall skipifsilent
