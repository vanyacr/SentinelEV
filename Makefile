CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
BIN := build/sentinelev
CONTROL := src/control.c
SOURCES := src/main.c $(CONTROL)
CONTROL_TEST := build/test_control

.PHONY: all smoke clean test-control
all: $(BIN)

$(BIN): $(SOURCES) $(wildcard include/*.h) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

smoke: $(BIN)
	@set -e; output=$$(./$(BIN)); printf '%s\n' "$$output"; \
	printf '%s\n' "$$output" | grep -Fxq 'SentinelEV foundation only | STOPPED | 0 km/h | PWM 0% | SOC 80%'; \
	printf '%s\n' "$$output" | grep -Fxq 'Simulation not implemented. No missions executed.'; \
	if ./$(BIN) --soc 21; then exit 1; else test $$? -eq 1; fi

$(CONTROL_TEST): tests/test_control.c $(CONTROL) include/control.h include/vehicle.h Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_control.c $(CONTROL) $(LDFLAGS) $(LDLIBS) -lm -o $@

test-control: $(CONTROL_TEST)
	./$(CONTROL_TEST)

clean:
	rm -f $(BIN) $(CONTROL_TEST)
