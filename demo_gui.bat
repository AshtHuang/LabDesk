@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist LabDesk.exe call build_gui.bat
if not exist LabDesk.exe exit /b 1
set "demo=%~dp0LabDesk-%RANDOM%-%RANDOM%"
mkdir "%demo%" || exit /b 1
copy sample.lab "%demo%\sample.lab" >nul || exit /b 1
copy conflict.lab "%demo%\conflict.lab" >nul || exit /b 1
copy LabDesk.exe "%demo%\LabDesk.exe" >nul || exit /b 1
mkdir "%demo%\Example" || exit /b 1
copy "Example\lab_state.txt" "%demo%\Example\lab_state.txt" >nul || exit /b 1
echo Demo directory: %demo%
start "" /d "%demo%" "%demo%\LabDesk.exe"
explorer.exe "%demo%"
popd
