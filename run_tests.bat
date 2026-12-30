@echo off
setlocal
set "TMPDIR=."
pushd "%~dp0" || exit /b 1
call build.bat || goto fail
set "LABDESK_CLASSROOM=1"
python -E test_lab.py .\lab_loan.exe || goto fail
python -E test_extra.py .\lab_loan.exe || goto fail
popd
exit /b 0
:fail
popd
exit /b 1
