CC      ?= cc
CXX     ?= c++
CFLAGS  ?= -O2 -g -std=c99 -Wall -Wextra
SAN      = -fsanitize=address,undefined -fno-omit-frame-pointer
ROUNDS  ?= 200000
BUILD    = build
# (only to compare with it)
PCRE2   ?= -I/usr/local/include -L/usr/local/lib -lpcre2-8

.PHONY: all tables test compare bench bench-pcre2 clean

all: test

# the generated tables in the header (categories, scripts, cases): generated again, from Unicode's files
tables:
	python3 tools/gen_tables.py

$(BUILD):
	mkdir -p $(BUILD)
$(BUILD)/api: tests/api.c pocketregex.c pocketregex.h | $(BUILD)
	$(CC) $(CFLAGS) $(SAN) tests/api.c pocketregex.c -o $@
$(BUILD)/cxx: tests/api.c pocketregex.c pocketregex.h | $(BUILD)
	$(CXX) -O1 -x c++ -std=c++11 -Wall tests/api.c pocketregex.c -o $@
$(BUILD)/fuzz: tests/fuzz.c pocketregex.h | $(BUILD)
	$(CC) $(CFLAGS) $(SAN) $< -o $@
$(BUILD)/compare: tests/compare.c pocketregex.h | $(BUILD)
	$(CC) $(CFLAGS) $(SAN) -Wno-deprecated-declarations $< $(PCRE2) -o $@
$(BUILD)/compare0: tests/compare.c pocketregex.h | $(BUILD)
	$(CC) $(CFLAGS) $(SAN) -Wno-deprecated-declarations -DPR_PATIENCE=0 $< $(PCRE2) -o $@
$(BUILD)/bench: tests/bench.c pocketregex.h | $(BUILD)
	$(CC) -O3 -std=c99 $< -o $@
$(BUILD)/bench-pcre2: tests/bench.c pocketregex.h | $(BUILD)
	$(CC) -O3 -std=c99 -DWITH_PCRE2 $< $(PCRE2) -o $@

test: $(BUILD)/api $(BUILD)/cxx $(BUILD)/fuzz
	$(BUILD)/api
	$(BUILD)/cxx
	$(BUILD)/fuzz $(ROUNDS)

# against PCRE2 (it has to be installed): random patterns, then FILES="testinput1 testinput4" (PCRE2's own tests)
# - & once more, writing down where we've been from the very first step
compare: $(BUILD)/compare $(BUILD)/compare0
	$(BUILD)/compare -r $(ROUNDS)
	$(BUILD)/compare -u $(ROUNDS)
	$(BUILD)/compare0 -r $(ROUNDS)
	$(BUILD)/compare0 -u $(ROUNDS)
	$(BUILD)/compare $(FILES)

bench: $(BUILD)/bench
	$(BUILD)/bench $(FILES)
bench-pcre2: $(BUILD)/bench-pcre2
	$(BUILD)/bench-pcre2 $(FILES)

clean:
	rm -rf $(BUILD)
