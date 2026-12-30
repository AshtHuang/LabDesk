@echo off
setlocal
set "root=%~dp0"
if not exist "%root%lab_loan.exe" call "%root%build.bat"
if not exist "%root%lab_loan.exe" exit /b 1
set "work=%TEMP%\lab-loan-%RANDOM%-%RANDOM%"
mkdir "%work%" || exit /b 1
copy "%root%lab_loan.exe" "%work%\lab_loan.exe" >nul || exit /b 1
pushd "%work%" || exit /b 1
echo Demo folder: %work%
for %%F in (demo_input demo_reload demo_twice demo_latest) do (
    echo ---------- %%F ----------
    ".\lab_loan.exe" --replay < "%root%%%F.txt" || goto fail
)
popd
exit /b 0
:fail
popd
exit /b 1
