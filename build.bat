@echo off

gcc -O2 -Wall -DUNICODE -D_UNICODE -municode -mwindows -o mininote.exe mininote.c -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -ldwmapi
