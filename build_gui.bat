@echo off
setlocal
pushd "%~dp0" || exit /b 1
windres labdesk.rc -O coff -o labdesk_res.o || goto fail
g++ -std=c++11 -Wall -Wextra -pedantic -static -municode -mwindows -DUNICODE -D_UNICODE desktop.cpp lab_loan.cpp inventory.cpp loan.cpp storage.cpp labdesk_res.o -o LabDesk.exe -lgdiplus -lcomctl32 -lgdi32 || goto fail
popd
exit /b 0
:fail
popd
exit /b 1
