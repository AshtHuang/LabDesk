@echo off
setlocal
pushd "%~dp0" || exit /b 1
g++ -std=c++11 -Wall -Wextra -pedantic -static main.cpp lab_loan.cpp inventory.cpp loan.cpp storage.cpp -o lab_loan.exe
set "status=%errorlevel%"
popd
exit /b %status%
