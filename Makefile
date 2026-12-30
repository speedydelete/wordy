
CXX = clang++

CXXFLAGS = -g -fdiagnostics-color=always -std=c++23 -Wall -Werror -Wpedantic -Wextra
CXXFLAGS += -O3 -march=native -mtune=native -flto -fvisibility=hidden -fvisibility-inlines-hidden -fno-stack-protector -fomit-frame-pointer
CXXFLAGS += -Wno-comment

# CXXFLAGS += -fsanitize=address,undefined

SEARCHER_SRC = src/searcher.cpp
SEARCHER_SRCS = src/searcher.cpp src/base.cpp src/params.cpp

TARGETS = searcher

.PHONY: all clean

all: $(TARGETS)

searcher: $(SEARCHER_SRCS)
	$(CXX) $(CXXFLAGS) $(SEARCHER_SRC) -o $@
	@printf "\n"

clean:
	rm -f $(TARGETS)
