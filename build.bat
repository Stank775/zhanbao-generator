@echo off
chcp 65001 >nul
setlocal
set "SRC=%~dp0"
set "BUILD=C:\QtBuild\ZhanbaoGenerator"
set "QT=C:\Qt\6.8.3\mingw_64"
set "MINGW=C:\Qt\Tools\mingw1310_64"
set "DIST=%SRC%dist"
set "PATH=%QT%\bin;%MINGW%\bin;%PATH%"
if not exist "%BUILD%" mkdir "%BUILD%"
if not exist "%DIST%" mkdir "%DIST%"
copy /Y "%SRC%src\*.cpp" "%BUILD%\" >nul
copy /Y "%SRC%src\*.h" "%BUILD%\" >nul
copy /Y "%SRC%src\zhanbao.pro" "%BUILD%\" >nul
copy /Y "%SRC%src\app.ico" "%BUILD%\" >nul
copy /Y "%SRC%src\app.rc" "%BUILD%\" >nul
copy /Y "%SRC%src\app.manifest" "%BUILD%\" >nul
cd /d "%BUILD%"
qmake zhanbao.pro
if errorlevel 1 goto :err
mingw32-make -j8
if errorlevel 1 goto :err
copy /Y "%BUILD%\release\ZhanbaoGenerator.exe" "%DIST%\ZhanbaoGenerator.exe" >nul
if errorlevel 1 goto :err
windeployqt --release --no-translations --no-opengl-sw --compiler-runtime "%DIST%\ZhanbaoGenerator.exe"
if errorlevel 1 goto :err
if not exist "%DIST%\translations" mkdir "%DIST%\translations"
copy /Y "%QT%\translations\qtbase_zh_CN.qm" "%DIST%\translations\qtbase_zh_CN.qm" >nul
echo BUILD OK: %DIST%\ZhanbaoGenerator.exe
exit /b 0
:err
echo BUILD FAILED
exit /b 1