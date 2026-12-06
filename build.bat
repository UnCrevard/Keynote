@echo off

set "exe=Mininote.exe"

taskkill /f /im %exe%

mingw32-make.exe

start /B %exe%
