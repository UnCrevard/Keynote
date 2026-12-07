rem @echo off

set "exe=Mininote.exe"
set "dest=%home%\Documents\Applications\Perso\"

taskkill /f /im %exe%

mingw32-make.exe

move %exe% %dest%

start /B %dest%%exe%
