CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
BIN := build/sentinelev
PLATFORM := src/can.c src/ipc.c src/platform.c src/scheduler.c src/scenario.c src/v2v.c src/navigation.c src/gps.c src/dashboard.c
CONTROL := src/control.c
CONTROL_TEST := build/test_control
SOURCES := src/main.c $(PLATFORM) $(CONTROL)
PLATFORM_TEST := build/test_platform
REPLAY_TEST := build/test_replay
NAV_TEST := build/test_navigation
CAN_TEST := build/test_can
DASH_TEST := build/test_dashboard
BURST_TEST := build/test_burst
PLATFORM_HEADERS := src/gps.h src/ipc.h src/scenario.h src/v2v.h src/can.h include/platform.h include/vehicle.h

.PHONY: test-control all smoke test-can test-platform test-replay test-navigation test-dashboard test-burst test clean
all: $(BIN)

$(BIN): $(SOURCES) $(PLATFORM_HEADERS) $(wildcard include/*.h) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

smoke: $(BIN)
	@set -e; output=$$(./$(BIN)); printf '%s\n' "$$output"; \
	printf '%s\n' "$$output" | grep -Fxq 'SentinelEV foundation only | STOPPED | 0 km/h | PWM 0% | SOC 80%'; \
	printf '%s\n' "$$output" | grep -Fxq 'Simulation not implemented. No missions executed.'; \
	if ./$(BIN) --soc 21; then exit 1; else test $$? -eq 1; fi

clean:
	rm -f $(BIN) $(CONTROL_TEST) $(CAN_TEST) $(PLATFORM_TEST) $(REPLAY_TEST) $(NAV_TEST) $(DASH_TEST) $(BURST_TEST)

$(CAN_TEST): tests/test_can.c src/can.c src/can.h include/platform.h include/vehicle.h Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) tests/test_can.c src/can.c $(LDFLAGS) $(LDLIBS) -o $@

test-can: $(CAN_TEST)
	./$(CAN_TEST)

$(PLATFORM_TEST): tests/test_platform.c $(PLATFORM) $(PLATFORM_HEADERS) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) tests/test_platform.c $(PLATFORM) -Wl,--wrap=pipe,--wrap=fork $(LDFLAGS) $(LDLIBS) -o $@

test-platform: $(PLATFORM_TEST)
	./$(PLATFORM_TEST)

$(REPLAY_TEST): tests/test_replay.c $(PLATFORM) $(PLATFORM_HEADERS) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) tests/test_replay.c $(PLATFORM) -Wl,--wrap=send $(LDFLAGS) $(LDLIBS) -o $@

test-replay: $(REPLAY_TEST)
	./$(REPLAY_TEST)

$(NAV_TEST): tests/test_navigation.c $(PLATFORM) $(PLATFORM_HEADERS) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) tests/test_navigation.c $(PLATFORM) $(LDFLAGS) $(LDLIBS) -o $@

test-navigation: $(NAV_TEST)
	./$(NAV_TEST)

$(BURST_TEST): tests/test_burst.c $(PLATFORM) $(PLATFORM_HEADERS) Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) tests/test_burst.c $(PLATFORM) $(LDFLAGS) $(LDLIBS) -o $@

test-burst: $(BURST_TEST)
	./$(BURST_TEST)

$(DASH_TEST): tests/test_dashboard.c src/dashboard.c src/gps.h include/platform.h include/vehicle.h Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_dashboard.c src/dashboard.c $(LDFLAGS) $(LDLIBS) -o $@

test-dashboard: $(DASH_TEST)
	./$(DASH_TEST)

test: smoke test-control test-can test-platform test-replay test-navigation test-dashboard

$(CONTROL_TEST): tests/test_control.c $(CONTROL) include/control.h include/vehicle.h Makefile
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_control.c $(CONTROL) $(LDFLAGS) $(LDLIBS) -lm -o $@

test-control: $(CONTROL_TEST)
	./$(CONTROL_TEST)
