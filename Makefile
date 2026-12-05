CC       = x86_64-w64-mingw32-gcc.exe
CFLAGS  ?= -O2 -s -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows
LDLIBS   = -lcomctl32 -lcomdlg32 -lgdi32 -lshell32

mininote.exe: mininote.c
	>$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f mininote.exe

.PHONY: clean