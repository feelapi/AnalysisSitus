@echo off

echo "*** Running jenkins-clone-data.bat..."

REM ===========================================================================
REM Configure environment on Jenkins machine
REM ===========================================================================

call "%~dp0"jenkins-custom.bat

REM ===========================================================================
REM Source test data from a locally maintained working copy of the
REM analysissitus_data repo instead of cloning it over the network.
REM
REM The layout expected at %ASI_DATA_LOCAL% is the same as a fresh clone
REM of git@gitlab.com:ssv/analysissitus_data.git, i.e. it must contain a
REM top-level "data" directory.
REM
REM Keeping the local copy up to date is a manual responsibility of the
REM machine owner. This script does not pull or fetch.
REM ===========================================================================

if "%ASI_DATA_LOCAL%"=="" set ASI_DATA_LOCAL=D:\Work\AnalysisSitusData

if not exist "%ASI_DATA_LOCAL%\data" (
    echo "*** ERROR: expected test data directory not found: %ASI_DATA_LOCAL%\data"
    echo "*** Set ASI_DATA_LOCAL to the local analysissitus_data checkout."
    exit /b 1
)

if exist data\private rmdir /s /q data\private
mkdir data\private

xcopy /s /e /i /q "%ASI_DATA_LOCAL%\data" data\private
if %ERRORLEVEL% NEQ 0 (
    echo "*** ERROR: xcopy failed to copy %ASI_DATA_LOCAL%\data into data\private"
    exit /b 1
)
