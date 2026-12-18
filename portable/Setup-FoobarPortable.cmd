@echo off
rem Double-click to set up foobar2000 Portable with FooEnhancements.
rem Works on its own: if the PowerShell script isn't next to this file, it is fetched from GitHub.
setlocal
set "PS1=%~dp0Setup-FoobarPortable.ps1"
if exist "%PS1%" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%PS1%" %*
) else (
  powershell -NoProfile -ExecutionPolicy Bypass -Command "[Net.ServicePointManager]::SecurityProtocol='Tls12'; $f=Join-Path $env:TEMP 'Setup-FoobarPortable.ps1'; Invoke-WebRequest 'https://raw.githubusercontent.com/TheDominionProject/FooEnhancements/main/portable/Setup-FoobarPortable.ps1' -OutFile $f -UseBasicParsing; & $f %*"
)
pause
