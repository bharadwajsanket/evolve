CC = cc
CFLAGS = -O3 -Wall -Wextra -Werror -std=c99

all: evolve view

evolve: src/evolve.c src/earth.h
	$(CC) $(CFLAGS) src/evolve.c -o evolve -lpthread -lm

view: src/view.c
	$(CC) $(CFLAGS) src/view.c -o view

test: tests/test_evolve.c src/evolve.c src/earth.h
	$(CC) -O2 -Wall -Wextra -Werror -Wno-unused-function -std=c99 -Isrc tests/test_evolve.c -o /tmp/test_evolve -lpthread -lm
	/tmp/test_evolve
	python3 -m py_compile src/server.py
	rm -f /tmp/test_evolve

clean:
	rm -f evolve view /tmp/test_evolve
