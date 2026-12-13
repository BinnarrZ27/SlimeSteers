@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Slime Steers 0.8.2
cd /d "%~dp0" || exit /b 1
echo SLIME STEERS   /   Install. Calibrate. Drive.
echo Close GTA, VODKA, Slime Steers and the old MOZA app first.
set "dest="
for %%D in ("..\mods" "..\vodka-win64\mods" "%USERPROFILE%\Downloads\vodka-win64\mods") do (
 if exist "%%~fD\moza_vi.asi" set "dest=%%~fD"
 if exist "%%~fD\SlimeSteers.asi" set "dest=%%~fD"
)
if not defined dest goto browse
echo Found "%dest%"
choice /m "Use this folder"
if errorlevel 2 goto browse
goto check
:browse
set "dest="
for /f "usebackq delims=" %%D in (`powershell.exe -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; $d=New-Object Windows.Forms.FolderBrowserDialog; $d.Description='Select the mods folder under vodka-win64'; $d.ShowNewFolderButton=$false; if ($d.ShowDialog() -eq 'OK') { $d.SelectedPath }"`) do set "dest=%%D"
if not defined dest exit /b 0
:check
if not exist "%dest%\." goto wrong
for %%D in ("%dest%") do if /i not "%%~nxD"=="mods" goto wrong
if not exist "%dest%\moza_vi.asi" if not exist "%dest%\SlimeSteers.asi" if not exist "%dest%\..\SDL3.dll" goto wrong
if not exist "payload\Slime Steers.exe" goto failed
if not exist "payload\SlimeSteers.asi" goto failed
if not exist "payload\SlimeSteers.ini" goto failed
echo Installing to "%dest%"
choice /m "Back up and install here"
if errorlevel 2 exit /b 0
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; foreach($n in @('Slime Steers.exe','SlimeSteers.asi','moza_vi.asi')) { $p=Join-Path $env:dest $n; if(Test-Path -LiteralPath $p){try{$f=[IO.File]::Open($p,'Open','ReadWrite','None'); $f.Dispose()}catch{Write-Host ('File busy or read-only: '+$p);exit 1}}}"
if errorlevel 1 (
 echo Stopped before making changes. Close Slime Steers and the game, check write access and retry.
 pause
 exit /b 1
)
set "backup=%dest%\..\Slime-Steers-backup-%RANDOM%-%RANDOM%"
mkdir "%backup%" || goto failed
for %%F in (moza_vi.asi moza_vi.ini moza_vi.cal SlimeSteers.asi SlimeSteers.ini SlimeSteers.cal SlimeSteers-Previous.ini "Slime Steers.exe" "MOZA Control Center.exe" SlimeSteers-Profile-1.ini SlimeSteers-Profile-2.ini SlimeSteers-Profile-3.ini SlimeSteers-Profile-4.ini SlimeSteers-Profile-5.ini SlimeSteers-Profile-6.ini SlimeSteers-Profile-7.ini SlimeSteers-Profile-8.ini) do (
 if exist "%dest%\%%~F" (
  copy /b /y "%dest%\%%~F" "%backup%\%%~F" >nul || goto failed
  fc /b "%dest%\%%~F" "%backup%\%%~F" >nul || goto failed
 )
)
echo Backup saved in "%backup%"
if exist "%dest%\moza_vi.asi" (
 del "%dest%\moza_vi.asi"
 if exist "%dest%\moza_vi.asi" goto failed
)
for %%E in (ini cal) do (
 if not exist "%dest%\SlimeSteers.%%E" if exist "%dest%\moza_vi.%%E" (
  copy /b "%dest%\moza_vi.%%E" "%dest%\SlimeSteers.%%E" >nul || goto rollback
  fc /b "%dest%\moza_vi.%%E" "%dest%\SlimeSteers.%%E" >nul || goto rollback
 )
)
if not exist "%dest%\SlimeSteers.ini" (
 copy /b "payload\SlimeSteers.ini" "%dest%\SlimeSteers.ini" >nul || goto rollback
)
if not exist "%dest%\SlimeSteers-Previous.ini" (
 copy /b "%dest%\SlimeSteers.ini" "%dest%\SlimeSteers-Previous.ini" >nul || goto rollback
 fc /b "%dest%\SlimeSteers.ini" "%dest%\SlimeSteers-Previous.ini" >nul || goto rollback
)
for %%F in ("Slime Steers.exe" SlimeSteers.asi) do (
 copy /b /y "payload\%%~F" "%dest%\%%~F" >nul || goto rollback
 fc /b "payload\%%~F" "%dest%\%%~F" >nul || goto rollback
)
echo Installed. Your existing steering settings take priority.
choice /m "Create or refresh the Slime Steers desktop shortcut"
if errorlevel 2 goto launch
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $desk=[Environment]::GetFolderPath('Desktop'); $s=(New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $desk 'Slime Steers.lnk')); $s.TargetPath=Join-Path $env:dest 'Slime Steers.exe'; $s.WorkingDirectory=$env:dest; $s.Save()"
if errorlevel 1 echo Shortcut unavailable. Open Slime Steers.exe from mods.
:launch
start "" "%dest%\Slime Steers.exe"
pause
exit /b 0
:rollback
echo Installation interrupted. Restoring previous files.
for %%F in ("Slime Steers.exe" SlimeSteers.asi SlimeSteers.ini SlimeSteers.cal SlimeSteers-Previous.ini moza_vi.asi) do (
 if exist "%backup%\%%~F" (
  copy /b /y "%backup%\%%~F" "%dest%\%%~F" >nul || echo Restore manually from "%backup%"
 ) else (
  if exist "%dest%\%%~F" del "%dest%\%%~F"
 )
)
:failed
echo Install failed. Check file permissions, running applications and START-HERE.txt.
pause
exit /b 1
:wrong
echo Select the existing VODKA mods folder. See START-HERE.txt.
pause
exit /b 1
