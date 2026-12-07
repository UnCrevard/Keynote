# Cible : mininote.exe (Win32)
#
# Windows natif (MinGW / MSYS2)  : mingw32-make
# Linux / macOS (cross-compile)  : make  (requiert mingw-w64,
#                                  ex. Debian/Ubuntu : apt install gcc-mingw-w64-x86-64)
# Compilateur personnalise       : make CC=i686-w64-mingw32-gcc
#
# Sources dans src/, objets dans obj/, Makefile et ressources a la racine.

OBJS    = obj/app.o obj/doc.o obj/edit.o obj/tree.o obj/menus.o obj/prefs.o
RC      ?= windres

ifeq ($(origin CC),default)
ifeq ($(OS),Windows_NT)
    CC = gcc
    RC = windres
else
    CC = x86_64-w64-mingw32-gcc
    RC = x86_64-w64-mingw32-windres
endif
endif

# Compilation : optimisation + avertissements + chaines Unicode
CFLAGS  ?= -O2 -Wall -Wextra -DUNICODE -D_UNICODE
# Edition de liens : strip, point d'entree wWinMain, app GUI
LDFLAGS ?= -s -municode -mwindows
LDLIBS   = -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -ldwmapi

mininote.exe: $(OBJS) obj/resources.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) obj/resources.o $(LDLIBS)

obj/%.o: src/%.c src/mininote.h | obj
	$(CC) $(CFLAGS) -c -o $@ $<

obj/resources.o: resources.rc app.manifest mininote.ico | obj
	$(RC) $< -O coff -o $@

obj:
	-mkdir obj

clean:
	rm -f mininote.exe app.o doc.o edit.o tree.o menus.o prefs.o resources.o
	rm -rf obj

.PHONY: clean
