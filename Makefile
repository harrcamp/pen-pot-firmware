CFLAGS ?= -std=c11 -O2 -Wall -Wextra -D_DEFAULT_SOURCE
CORE = src/buttons.c src/actions.c src/approvals.c src/link.c src/sha256.c

test: tests/test_sun tests/test_app tests/test_approvals tools/cup_sim
	./tests/test_sun
	./tests/test_app
	./tests/test_approvals
	python3 bridge/tests/test_bridge.py
tests/test_sun: tests/test_sun.c src/sun.c src/light_bar.c src/sun.h src/light_bar.h tests/expected_sun.h
	$(CC) $(CFLAGS) -o $@ tests/test_sun.c src/sun.c src/light_bar.c -lm
tests/test_app: tests/test_app.c src/app.c src/app.h src/sun.c src/light_bar.c src/hal.h src/pens.h src/ui.h $(CORE)
	$(CC) $(CFLAGS) -o $@ tests/test_app.c src/app.c src/sun.c src/light_bar.c $(CORE) -lm
tests/test_approvals: tests/test_approvals.c $(CORE) src/buttons.h src/actions.h src/approvals.h src/link.h src/sha256.h
	$(CC) $(CFLAGS) -o $@ tests/test_approvals.c $(CORE)
sim: tools/cup_sim
tools/cup_sim: tools/cup_sim.c $(CORE)
	$(CC) $(CFLAGS) -o $@ tools/cup_sim.c $(CORE)
check-main:
	$(CC) $(CFLAGS) -fsyntax-only src/main.c
clean:
	rm -f tests/test_sun tests/test_app tests/test_approvals tools/cup_sim
.PHONY: test sim check-main clean
