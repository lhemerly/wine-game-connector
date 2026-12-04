PREFIX ?= /usr/local
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror -pedantic
.PHONY: all check install clean
all: wine-input-adapter wine-game-x11
wine-input-adapter: sash.c sash-x11.h x11-target.h
	$(CC) $(CFLAGS) -o $@ $< -lX11 -lXtst
wine-game-x11: input.c x11-target.h
	$(CC) $(CFLAGS) -o $@ $< -lX11 -lXtst
check: all
	python3 test_adapter.py
	bash -n wine-game-connector
	./wine-game-connector --help >/dev/null
	./wine-game-connector sash < fixtures/asymmetric.sash | grep -Fx 'decoded,-7,11,-2'
	! ./wine-game-connector click :999 0x1 Example 40 40 1
install: all
	install -d "$(DESTDIR)$(PREFIX)/bin"
	install -m 755 wine-game-connector wine-input-adapter wine-game-x11 "$(DESTDIR)$(PREFIX)/bin/"
clean:
	rm -f wine-input-adapter wine-game-x11
