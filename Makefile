# Cible : mininote.exe (Win32)
#
# Windows natif (MinGW / MSYS2)  : make
# Linux / macOS (cross-compile)  : make  (requiert mingw-w64,
#                                  ex. Debian/Ubuntu : apt install gcc-mingw-w64-x86-64)
# Compilateur personnalise       : make CC=i686-w64-mingw32-gcc

ifeq ($(origin CC),default)
ifeq ($(OS),Windows_NT)
    CC = gcc
    RC = windres
else
    ifeq ($(shell uname -s 2>/dev/null),Linux)
        CC = x86_64-w64-mingw32-gcc
        RC = x86_64-w64-mingw32-windres
    else
        CC = gcc
        RC = windres
    endif
endif
endif
CFLAGS  ?= -O2 -s -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows
LDLIBS   = -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -ldwmapi

mininote.exe: mininote.o resources.o
	$(CC) $(CFLAGS) -o $@ mininote.o resources.o $(LDLIBS)

mininote.o: mininote.c
	$(CC) $(CFLAGS) -c -o $@ mininote.c

resources.o: resources.rc app.manifest mininote.ico
	$(RC) $< -O coff -o $@

clean:
	rm -f mininote.exe mininote.o resources.o

.PHONY: clean
