@echo off
setlocal
set "TMPDIR=."
pushd "%~dp0" || exit /b 1
call run_tests.bat || goto fail
call build_gui.bat || goto fail
python -E test_gui.py || goto fail
python -E test_inventory.py || goto fail
python -E test_modes.py || goto fail
python -E test_inventory.py --clock || goto fail
python -E test_clock_gui.py || goto fail
popd
exit /b 0
:fail
popd
exit /b 1
