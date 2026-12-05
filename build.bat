@echo off

windres resources.rc -O coff -o resources.o
gcc -O2 -Wall -DUNICODE -D_UNICODE -municode -mwindows -o mininote.exe mininote.c resources.o -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -ldwmapi
