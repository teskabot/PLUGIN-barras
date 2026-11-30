; Instalador de BARRAS para Windows (Inno Setup 6).
; No se compila a mano: usar build_installer.ps1, que compila el plugin, arma
; build\installer\stage y llama a ISCC con la versión del CMakeLists.

#define AppName "BARRAS"
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Stage "..\build\installer\stage"

[Setup]
AppId={{3951936F-57FC-4031-9B21-96C3810941B7}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=teskadev
DefaultDirName={autopf}\Barras
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=BARRAS-Setup-{#AppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
SetupIconFile=Barras.ico
UninstallDisplayIcon={app}\Barras.ico
InfoAfterFile=LEEME.txt
UninstallDisplayName={#AppName}
; If the DAW has the plugin loaded, offer to close it instead of failing on a locked file.
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Messages]
es.WelcomeLabel2=Esto va a instalar [name/ver]: un plugin VST3 que transcribe en vivo lo que rapeás o cantás, para tener la letra lista para editar.%n%nTodo corre en tu PC: tu voz no se sube a ningún lado.%n%nCerrá Ableton Live (o tu DAW) antes de seguir.

[Files]
Source: "{#Stage}\Barras.vst3\*"; DestDir: "{commoncf64}\VST3\Barras.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "LEEME.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "Barras.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\Fonts\OFL-*.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "THIRD_PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Code]
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Models: String;
begin
  { The voice models (150-600 MB each) are downloaded by the plugin into AppData. }
  if CurUninstallStep = usPostUninstall then
  begin
    Models := ExpandConstant('{userappdata}\Barras');
    if DirExists(Models) and not UninstallSilent then
      if MsgBox('¿Borrar también los modelos de voz descargados?' + #13#10 +
                '(' + Models + ')' + #13#10#13#10 +
                'Si pensás volver a instalar BARRAS, dejalos y no vas a tener que bajarlos de nuevo.',
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(Models, True, True, True);
  end;
end;
