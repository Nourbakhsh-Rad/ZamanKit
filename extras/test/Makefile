# Host (PC) unit tests. Needs only g++ (or clang++).
#   make            all tests, with AddressSanitizer + UBSan
#   make strict     the same with -Wpedantic -Werror, no sanitizers
#   make lint       the library sources with -Wconversion -Wshadow -Werror
CXX      ?= g++
SRC      := ../../src
SOURCES  := $(wildcard $(SRC)/*.cpp)
HEADERS  := $(wildcard $(SRC)/*.h)
TESTS    := test_calendar test_tz test_tzbuilder test_tzinfo test_datetime
CXXFLAGS ?= -std=c++11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all

.PHONY: all strict lint run clean
all: run

strict:
	$(MAKE) clean
	$(MAKE) run CXXFLAGS="-std=c++11 -Wall -Wextra -Wpedantic -Werror -O1 -g"

lint:
	$(CXX) -std=c++11 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -fsyntax-only -I$(SRC) $(SRC)/ZamanCalendar.cpp $(SRC)/TzInfo.cpp

%: %.cpp $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -I$(SRC) -o $@ $< $(SOURCES)

run: $(TESTS)
	@for t in $(TESTS); do echo "== $$t"; ./$$t || exit 1; done

clean:
	rm -f $(TESTS)
