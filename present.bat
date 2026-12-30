@echo off
setlocal
set "root=%~dp0"
if not exist "%root%lab_loan.exe" call "%root%build.bat"
if not exist "%root%lab_loan.exe" exit /b 1
set "work=%TEMP%\lab-talk-%RANDOM%-%RANDOM%"
mkdir "%work%" || exit /b 1
copy "%root%lab_loan.exe" "%work%\lab_loan.exe" >nul || exit /b 1
pushd "%work%" || exit /b 1
echo Working folder: %work%
echo A. Two oscilloscopes, one reservation.
".\lab_loan.exe" --replay < "%root%demo_ids.txt" || goto fail
call :next "%~1"
echo B. Overlap, adjacency, and return.
".\lab_loan.exe" --replay < "%root%demo_edges.txt" || goto fail
call :next "%~1"
echo B. Save after a rejected request.
".\lab_loan.exe" --replay < "%root%demo_input.txt" || goto fail
call :next "%~1"
echo B. New process. Load and return.
".\lab_loan.exe" --replay < "%root%demo_reload.txt" || goto fail
call :next "%~1"
echo C. Save twice to the same path.
".\lab_loan.exe" --replay < "%root%demo_twice.txt" || goto fail
type lab_state.txt
call :next "%~1"
echo C. Restart and verify the second save.
".\lab_loan.exe" --replay < "%root%demo_latest.txt" || goto fail
call :next "%~1"
echo C. Load a conflicting file into a nonempty Lab.
mkdir corrupt || goto fail
copy lab_loan.exe corrupt\lab_loan.exe >nul || goto fail
cd corrupt || goto fail
copy /Y "%root%conflict.lab" lab_state.txt >nul || goto fail
type lab_state.txt
".\lab_loan.exe" --replay < "%root%demo_bad.txt" || goto fail
popd
exit /b 0
:next
if /i not "%~1"=="auto" pause
exit /b 0
:fail
popd
exit /b 1
