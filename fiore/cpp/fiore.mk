FIORE_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))/fiore

FIORE_UTILS_SRCS  := $(wildcard $(FIORE_DIR)/utils/*.cpp)
FIORE_CLINGO_SRCS := $(wildcard $(FIORE_DIR)/clingo/*.cpp) $(wildcard $(FIORE_DIR)/model/*.cpp)
FIORE_SRCS        := $(FIORE_UTILS_SRCS) $(FIORE_CLINGO_SRCS)

FIORE_CPPFLAGS    := -I$(FIORE_DIR)/..
