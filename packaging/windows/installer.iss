; The Windows installer, built by Inno Setup from the folder tools/package.sh made:
;   ISCC /DVersion=v0.1.0 /DSource=dist\ReSettlered4 /DOutput=dist installer.iss
; /DArch=arm64 for the package of arm64 Windows, x86_64 without it.
; Per user without administrator rights, in German or English after the Windows
; display language; uninstalling asks before it deletes the data folder.
#if VER < EncodeVer(6, 7, 0)
  #error Inno Setup 6.7 or newer is needed: the background picture (WizardBackImageFile) came with it
#endif
#ifndef Version
  #define Version "dev"
#endif
#ifndef Source
  #define Source "..\..\dist\ReSettlered4"
#endif
#ifndef Output
  #define Output "..\..\dist"
#endif
#ifndef Arch
  #define Arch "x86_64"
#endif
#if Arch == "arm64"
  #define Architectures "arm64"
#else
  #define Architectures "x64compatible"
#endif

[Setup]
AppId={{10DA5A32-1568-4FF9-96BD-21F2C222E4E8}
AppName=ReSettlered IV
AppVersion={#Version}
AppVerName=ReSettlered IV {#Version}
AppPublisher=ReSettlered IV
AppPublisherURL=https://github.com/fthomys/ReSettlered4
AppSupportURL=https://github.com/fthomys/ReSettlered4/issues
DefaultDirName={autopf}\ReSettlered4
DefaultGroupName=ReSettlered IV
DisableProgramGroupPage=yes
; the welcome page says what the game needs; the summary would only repeat the folder
DisableWelcomePage=no
DisableReadyPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
ShowLanguageDialog=auto
ArchitecturesAllowed={#Architectures}
ArchitecturesInstallIn64BitMode={#Architectures}
OutputDir={#Output}
OutputBaseFilename=ReSettlered4-{#Version}-windows-{#Arch}-setup
SetupIconFile=..\..\assets\icon.ico
UninstallDisplayIcon={app}\ReSettlered4.exe
Compression=lzma2
SolidCompression=yes
; dark like the launcher, whatever Windows is set to
WizardStyle=modern dark
WizardBackImageFile=..\..\assets\installer-back-*.png
WizardImageFile=..\..\assets\installer-side-*.png
WizardSmallImageFile=..\..\assets\installer-small-*.png
WizardImageBackColor=$1d2835
WizardSmallImageBackColor=$1d2835

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[Messages]
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%nWith ReSettlered IV you play The Settlers IV Gold Edition as a native program. The game is not included: you need your own copy, the Gold Edition from GOG. The first start asks for the folder the game is installed in.
de.WelcomeLabel2=Dieser Assistent installiert [name/ver] auf deinem Computer.%n%nMit ReSettlered IV spielst du Die Siedler IV Gold Edition als natives Programm. Das Spiel ist nicht enthalten: Du brauchst deine eigene Kopie, die Gold Edition von GOG. Beim ersten Start fragt ReSettlered IV nach dem Ordner, in dem das Spiel installiert ist.
en.FinishedLabel=ReSettlered IV is installed. Start it from the Start menu or the desktop.
de.FinishedLabel=ReSettlered IV ist installiert. Du startest es über das Startmenü oder den Desktop.

[CustomMessages]
en.DeleteData=Also delete ReSettlered IV's data folder?%n%n%1%n%nIt holds your saved games, the settings and the translated game. Keep it to play on after installing ReSettlered IV again.
de.DeleteData=Auch den Datenordner von ReSettlered IV löschen?%n%n%1%n%nEr enthält deine Spielstände, die Einstellungen und das übersetzte Spiel. Behalte ihn, um nach einer neuen Installation weiterzuspielen.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Source}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; an older version's resources, so files it had and this one lacks go
Type: filesandordirs; Name: "{app}\tcc"

[Icons]
Name: "{autoprograms}\ReSettlered IV"; Filename: "{app}\ReSettlered4.exe"
Name: "{autodesktop}\ReSettlered IV"; Filename: "{app}\ReSettlered4.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ReSettlered4.exe"; Description: "{cm:LaunchProgram,ReSettlered IV}"; Flags: nowait postinstall skipifsilent
; the launcher's update runs this installer with /SILENT /RELAUNCH=1 and quits; the
; new version starts once it is in place (runtime/update.c)
Filename: "{app}\ReSettlered4.exe"; Flags: nowait skipifnotsilent; Check: Relaunch

[Code]
function Relaunch: Boolean;
begin
  Result := ExpandConstant('{param:RELAUNCH|0}') = '1';
end;

// The data folder is SDL's preferences folder (video_pref_path); a silent
// uninstall keeps it, since nobody was asked.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Data: String;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  Data := ExpandConstant('{userappdata}\ReSettlered4');
  if DirExists(Data) and not UninstallSilent and
     (MsgBox(FmtMessage(CustomMessage('DeleteData'), [Data]), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES) then
    DelTree(Data, True, True, True);
end;
