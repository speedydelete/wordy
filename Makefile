
CXX = clang++

CXXFLAGS = -g -fdiagnostics-color=always -std=c++23 -Wall -Werror -Wpedantic -Wextra
CXXFLAGS += -O3 -march=native -mtune=native -flto -fvisibility=hidden -fvisibility-inlines-hidden -fno-stack-protector -fomit-frame-pointer

# CXXFLAGS += -fsanitize=address,undefined

SEARCHER_SRCS = src/searcher.cpp

TARGETS = searcher

.PHONY: all clean

all: $(TARGETS)

searcher:
	$(CXX) $(CXXFLAGS) $(SEARCHER_SRCS) -o $@

clean:
	rm -f $(TARGETS)
