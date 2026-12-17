CFLAGS ?= -std=c11 -O2 -Wall -Wextra -D_DEFAULT_SOURCE
test: tests/test_sun tests/test_app
	./tests/test_sun
	./tests/test_app
tests/test_sun: tests/test_sun.c src/sun.c src/light_bar.c src/sun.h src/light_bar.h tests/expected_sun.h
	$(CC) $(CFLAGS) -o $@ tests/test_sun.c src/sun.c src/light_bar.c -lm
tests/test_app: tests/test_app.c src/app.c src/app.h src/sun.c src/light_bar.c src/hal.h src/pens.h
	$(CC) $(CFLAGS) -o $@ tests/test_app.c src/app.c src/sun.c src/light_bar.c -lm
clean:
	rm -f tests/test_sun tests/test_app
.PHONY: test clean
