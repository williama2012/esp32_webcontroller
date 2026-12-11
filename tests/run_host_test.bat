@echo off
rem Host-side unit test for the subscriber topic matcher (esp32_topic_match.h).
rem Requires the Visual Studio C++ build tools (cl.exe via vcvars64.bat);
rem exits 0 with a [SKIP] note when they are not installed.
setlocal
set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" (
  echo [SKIP] %VCVARS% not found - install the VS C++ build tools to run this test
  exit /b 0
)
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
  echo [SKIP] vcvars64.bat failed to initialize
  exit /b 0
)
set OUTDIR=%TEMP%\esp32_topic_test
if not exist "%OUTDIR%" mkdir "%OUTDIR%"
cl /nologo /EHsc /W4 /Od "%~dp0topic_match_test.cpp" /Fe:"%OUTDIR%\topic_match_test.exe" /Fo:"%OUTDIR%\\"
if errorlevel 1 (
  echo [FAIL] host test compile
  exit /b 1
)
"%OUTDIR%\topic_match_test.exe"
exit /b %errorlevel%
