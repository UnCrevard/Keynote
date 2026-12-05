# Cible : mininote.exe (Win32)
#
# Windows natif (MinGW / MSYS2)  : make
# Linux / macOS (cross-compile)  : make  (requiert mingw-w64,
#                                  ex. Debian/Ubuntu : apt install gcc-mingw-w64-x86-64)
# Compilateur personnalise       : make CC=i686-w64-mingw32-gcc

ifeq ($(origin CC),default)
ifeq ($(OS),Windows_NT)
    CC = gcc
else
    ifeq ($(shell uname -s 2>/dev/null),Linux)
        CC = x86_64-w64-mingw32-gcc
    else
        CC = gcc
    endif
endif
endif
CFLAGS  ?= -O2 -s -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows
LDLIBS   = -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -ldwmapi

mininote.exe: mininote.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f mininote.exe

.PHONY: clean
