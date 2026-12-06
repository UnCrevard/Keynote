# Cible : mininote.exe (Win32)
#
# Windows natif (MinGW / MSYS2)  : mingw32-make
# Linux / macOS (cross-compile)  : make  (requiert mingw-w64,
#                                  ex. Debian/Ubuntu : apt install gcc-mingw-w64-x86-64)
# Compilateur personnalise       : make CC=i686-w64-mingw32-gcc

OBJS    = app.o doc.o edit.o tree.o menus.o prefs.o
RC      ?= windres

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
CFLAGS  ?= -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows
LDFLAGS ?= -s
LDLIBS   = -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -ldwmapi

mininote.exe: $(OBJS) resources.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) resources.o $(LDLIBS)

%.o: %.c mininote.h
	$(CC) $(CFLAGS) -c -o $@ $<

resources.o: resources.rc app.manifest mininote.ico
	$(RC) $< -O coff -o $@

clean:
	rm -f mininote.exe $(OBJS) resources.o

.PHONY: clean
