CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -Os -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections
LDFLAGS = -Wl,--gc-sections -lwayland-client
PREFIX = $(HOME)/.local
WL_PROTO_DIR = /usr/share/wayland-protocols/stable

all: minesweeper

minesweeper: main.o game.o render.o xdg-shell-protocol.o
	$(CC) $(CFLAGS) -o $@ main.o game.o render.o xdg-shell-protocol.o $(LDFLAGS)

test_game: test_game.o game.o
	$(CC) $(CFLAGS) -o $@ test_game.o game.o

main.o: main.c game.h render.h xdg-shell-client-protocol.h
	$(CC) $(CFLAGS) -c main.c

game.o: game.c game.h
	$(CC) $(CFLAGS) -c game.c

render.o: render.c game.h render.h
	$(CC) $(CFLAGS) -c render.c

test_game.o: test_game.c game.h
	$(CC) $(CFLAGS) -c test_game.c

xdg-shell-client-protocol.h: $(WL_PROTO_DIR)/xdg-shell/xdg-shell.xml
	wayland-scanner client-header $< $@

xdg-shell-protocol.c: $(WL_PROTO_DIR)/xdg-shell/xdg-shell.xml
	wayland-scanner private-code $< $@

xdg-shell-protocol.o: xdg-shell-protocol.c
	$(CC) $(CFLAGS) -c xdg-shell-protocol.c

test: test_game
	./test_game

lint:
	$(HOME)/.local/bin/cstyle -W game.h game.c render.h render.c main.c test_game.c

install: minesweeper
	install -Dm755 -s minesweeper $(PREFIX)/bin/minesweeper

clean:
	rm -f minesweeper test_game *.o *-protocol.c *-client-protocol.h

.PHONY: all test lint install clean
