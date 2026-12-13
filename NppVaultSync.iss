#define MyAppName "NppVaultSync"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "NppVaultSync"
#define MyPluginDll "build\Release\NppVaultSync.dll"

[Setup]
AppId={{8F3B2E1A-4D9C-4E7A-9B12-6C5D4E3F2A10}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={code:GetNppDir}
DisableProgramGroupPage=yes
UninstallFilesDir={app}\plugins\NppVaultSync
DirExistsWarning=no
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=dist
OutputBaseFilename=NppVaultSync_Setup_v{#MyAppVersion}_x64
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "{#MyPluginDll}"; DestDir: "{app}\plugins\NppVaultSync"; Flags: ignoreversion

[Run]
Filename: "{app}\notepad++.exe"; Description: "Launch Notepad++"; Flags: nowait postinstall skipifsilent; Check: NppExeExists

[Code]
function GetNppDir(Param: String): String;
var
  Dir: String;
begin
  if RegQueryStringValue(HKLM64, 'SOFTWARE\Notepad++', '', Dir) and DirExists(Dir) then
  begin
    Result := Dir;
    Exit;
  end;
  if RegQueryStringValue(HKLM32, 'SOFTWARE\Notepad++', '', Dir) and DirExists(Dir) then
  begin
    Result := Dir;
    Exit;
  end;
  Result := ExpandConstant('{autopf}\Notepad++');
end;

function NppExeExists(): Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\notepad++.exe'));
end;

function InitializeSetup(): Boolean;
begin
  Result := True;
  while FindWindowByClassName('Notepad++') <> 0 do
  begin
    if MsgBox('Notepad++ is currently running. Please close it and click Retry.',
              mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;
