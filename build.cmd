@echo off
cd /d %~dp0
set "src=src"
set "build=build"

if not exist "%build%" mkdir "%build%"
if not exist bin\nuget.exe powershell -c Invoke-WebRequest -Uri https://dist.nuget.org/win-x86-commandline/latest/nuget.exe  -OutFile bin\nuget.exe
if not exist packages bin\nuget.exe install Microsoft.Web.WebView2 -Version 1.0.3405.78 -OutputDirectory packages
if not exist packages bin\nuget.exe install Microsoft.Windows.ImplementationLibrary -Version 1.0.250325.1 -OutputDirectory packages


pushd "%build%"
cl /nologo /W4 /EHsc /MD /std:c++17 /I "..\src" /I "..\packages\Microsoft.Web.WebView2.1.0.3405.78\build\native\include" /I "..\packages\Microsoft.Windows.ImplementationLibrary.1.0.250325.1\include" /Fe:EdgeCord.exe /diagnostics:caret /permissive- /DUNICODE /D_UNICODE /DNOMINMAX "..\src\main.cpp" "..\src\borderless.cpp" /link /subsystem:windows /entry:mainCRTStartup dwmapi.lib user32.lib gdi32.lib advapi32.lib ole32.lib oleaut32.lib shell32.lib "..\packages\Microsoft.Web.WebView2.1.0.3405.78\build\native\x64\WebView2LoaderStatic.lib"
popd