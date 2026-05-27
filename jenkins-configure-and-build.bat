@echo off

echo "*** Running jenkins-configure-and-build.bat..."

REM ===========================================================================
REM Configure environment on Jenkins machine
REM ===========================================================================

call "%~dp0"jenkins-custom.bat
if exist "%~dp0jenkins-secrets.bat" call "%~dp0"jenkins-secrets.bat

REM ===========================================================================
REM Copy and unpack 3-rd parties
REM ===========================================================================

mkdir 3rd-parties-arc

echo "*** Copying the 3-rd parties %JENKINS_3RDPARTIES_ARCHIVE_DIR%\%JENKINS_3RDPARTIES_ARCHIVE%"

copy %JENKINS_3RDPARTIES_ARCHIVE_DIR%\%JENKINS_3RDPARTIES_ARCHIVE% 3rd-parties-arc
copy %JENKINS_3RDPARTIES_ARCHIVE_DIR%\%JENKINS_3RDPARTIES_FBX_ARCHIVE% 3rd-parties-arc
copy %JENKINS_3RDPARTIES_ARCHIVE_DIR%\7z.dll 3rd-parties-arc
copy %JENKINS_3RDPARTIES_ARCHIVE_DIR%\7z.exe 3rd-parties-arc
copy jenkins-install-products.bat 3rd-parties-arc

cd 3rd-parties-arc

call "jenkins-install-products.bat" ..\3rd-parties

cd ..

set "JENKINS_3RDPARTIES=%~dp03rd-parties"

REM ===========================================================================
REM Configure environment
REM ===========================================================================

set "JENKINS_JOB_DIR=%~dp0"
echo JENKINS_JOB_DIR: %JENKINS_JOB_DIR%
set "ASI_DOCS=%~dp0docs/www"

REM ===========================================================================
REM Prepare build and install directories for CMake
REM ===========================================================================

echo Create cmake-build-dir and cmake-install-dir

mkdir cmake-build-dir
mkdir cmake-install-dir

REM ===========================================================================
REM Run CMake from build directory: configure
REM ===========================================================================

cd cmake-build-dir

echo "*** Running CMake configuration..."

"%JENKINS_CMAKE_BIN%\cmake.exe" -G"Visual Studio 16 2019" -A x64 -DCMAKE_BUILD_TYPE=Release ^
-DUSE_CONSOLE=true -DUSE_THREADING=true -DUSE_RAPIDJSON=true -DUSE_FBX_SDK=true -DUSE_MOBIUS=true ^
-DDISTRIBUTION_GENERATE_DOC=false ^
-D3RDPARTY_mobius_DIR=%JENKINS_3RDPARTIES_MOBIUS_DIR% ^
-D3RDPARTY_DIR:PATH=%JENKINS_3RDPARTIES% -DINSTALL_DIR:PATH=../cmake-install-dir ../

REM ===========================================================================
REM CMake build and install
REM ===========================================================================

echo "*** Running compilation in Release mode..."

"%JENKINS_CMAKE_BIN%\cmake.exe" --build . --config Release --target INSTALL

REM ===========================================================================
REM Generate docs
REM ===========================================================================

echo "*** Generating commands list..."

cd ../cmake-install-dir/bin

asiExe.exe /gendoc

cd ../..

REM ===========================================================================
REM Publish docs to analysissitus.org
REM ===========================================================================

if "%DOCS_UNPACK_URL%"=="" (
    echo "*** WARNING: DOCS_UNPACK_URL not configured, skipping docs publish."
    goto :skip_docs
)

echo "*** Uploading docs/www in chunks..."

powershell -ExecutionPolicy Bypass -File "%~dp0jenkins-upload-docs.ps1" -SourceDir "docs\www" -UploadUrl "%DOCS_UNPACK_URL%" -Token "%DOCS_UNPACK_TOKEN%"

if %ERRORLEVEL% NEQ 0 (
    echo "*** WARNING: Docs upload failed."
    goto :skip_docs
)

:skip_docs

REM ===========================================================================
REM Prepare installer
REM ===========================================================================

xcopy /S /Y cmake-build-dir\setup .\setup

echo "*** Running installation packaging..."

"%JENKINS_3RDPARTIES%\innosetup6\ISCC.exe" .\setup\setup.iss
