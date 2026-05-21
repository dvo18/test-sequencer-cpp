.PHONY: install build test run clean

# ── Install ───────────────────────────────────────────────────────────────────
install:
	sudo apt-get update -qq
	sudo apt-get install -y cmake g++ libgtest-dev

# ── Build ─────────────────────────────────────────────────────────────────────
build:
	mkdir -p build
	cd build && cmake .. -DCMAKE_BUILD_TYPE=Release
	cd build && cmake --build .
	cp sequences/telemetry_test.json build/sequences/ 2>/dev/null || true

# ── Test ──────────────────────────────────────────────────────────────────────
test: build
	cd build && ./run_tests

# ── Run ───────────────────────────────────────────────────────────────────────
# Run the executable from the project root so that relative paths
# (sequences/ and reports/) resolve to the root, not to build/.
run: build
	mkdir -p reports
	./build/test_sequencer

# ── Clean ─────────────────────────────────────────────────────────────────────
clean:
	rm -rf build