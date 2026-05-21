# ------------------------------------------------------------------
# Settings include
include settings.mk

# ------------------------------------------------------------------
# Compiler
CC = gcc

# ------------------------------------------------------------------
# Source files
SRC = src/driver.c

# Library source files under src/lib
LIB_SRC := $(wildcard src/lib/*.c)
LIB_OBJ := $(patsubst src/lib/%.c,obj/lib/%.o,$(LIB_SRC))

# Main object file
DRIVER_OBJ := obj/driver.o

# Output binary
DRIVER_BIN := bin/driver
BINS := $(DRIVER_BIN)

# ------------------------------------------------------------------
# Include directories
IDIRS += $(addsuffix /src,$(STATIC_LIBPATHS) .) src/lib

# Library directories
LIBDIRS := $(addsuffix /bin,$(STATIC_LIBPATHS))

# Static library dependencies
DEPS := $(foreach STL,$(STATIC_LIBPATHS),$(STL:%=%/bin/lib$(notdir $(STL)).a))

# Header files (driver + libs)
SRCS_H := $(wildcard src/*.h) $(wildcard src/lib/*.h)

# ------------------------------------------------------------------
# Build types
.PHONY: all debug release

all: debug

debug: CFLAGS = -ggdb -Wall -Wextra $(CDEBUG)
debug: $(BINS)

release: CFLAGS = $(CRELEASE)
release: $(BINS)

# ------------------------------------------------------------------
# Clean
.PHONY: clean
clean:
	-rm -rfv obj bin

# ------------------------------------------------------------------
# Compile driver object
$(DRIVER_OBJ): $(SRC) $(SRCS_H) $(DEPS)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o "$@" $< $(IDIRS:%=-I%)

# Compile library objects
obj/lib/%.o: src/lib/%.c $(SRCS_H)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o "$@" $< $(IDIRS:%=-I%)

# ------------------------------------------------------------------
# Build driver executable
$(DRIVER_BIN): $(DRIVER_OBJ) $(LIB_OBJ)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o "$@" $^ \
	$(IDIRS:%=-I%) \
	$(LIBDIRS:%=-L%) \
	$(LIBS:%=-l%)

# ------------------------------------------------------------------
# Dependencies for static libraries
.SECONDEXPANSION:
$(DEPS): $$(shell find $$(patsubst %bin/,%src/,$$(dir $$@)) -iname "*.c" -or -iname "*.h")
	make --no-print-directory -C $(patsubst %bin/,%,$(dir $@)) \
	3>&1 1>&2 2>&3 | \
	sed -E 's,(src/)[^ ]+\.(c|h)\:,$(patsubst %bin/,%,$(dir $@))&,' \
	3>&2 2>&1 1>&3

# ------------------------------------------------------------------
# Phony targets
.PHONY: driver
driver: $(DRIVER_BIN)

.PHONY: memcheck-driver
memcheck-driver: debug
	valgrind --leak-check=full $(MEMCHECK_FLAGS) ./$(DRIVER_BIN) $(ARGS)

.PHONY: helgrind-driver
helgrind-driver: debug
	valgrind --tool=helgrind $(HELGRIND_FLAGS) ./$(DRIVER_BIN) $(ARGS)
