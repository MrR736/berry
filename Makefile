# Berry Makefile

CFLAGS      = -Wall -Wextra -std=c99 -pedantic-errors -O2
DEBUG_FLAGS = -O0 -g -DBE_DEBUG
TEST_FLAGS  = $(DEBUG_FLAGS) --coverage -fno-omit-frame-pointer \
              -fsanitize=address -fsanitize=undefined

LIBS        = -lm
LFLAGS      =
TARGET      = berry
CC          = gcc

PREFIX      = /usr/local
BINDIR      = $(PREFIX)/bin

INCPATH     = src default include
SRCPATH     = src default

GENERATE    = generate
CONFIG      = default/berry_conf.h
COC         = tools/coc/coc
CONST_TAB   = $(GENERATE)/be_const_strtab.h

# Platform configuration
ifeq ($(OS),Windows_NT)
    CFLAGS += -Wno-format
    LFLAGS += -Wl,--out-implib,berry.lib

    TARGET := $(TARGET).exe

    PYTHON ?= python
    COC := $(PYTHON) $(COC)

    RM = rm -f
    MKDIR = mkdir -p
else
    CFLAGS += -DUSE_READLINE_LIB
    LIBS += -lreadline -ldl

    OS := $(shell uname -s)

    ifeq ($(OS),Linux)
        LFLAGS += -Wl,--export-dynamic
    endif

    RM = rm -f
    MKDIR = mkdir -p
endif

# Command output
ifneq ($(V),1)
    Q = @
    MSG = @echo
else
    Q =
    MSG = @true
endif

# Sources and objects
SRCS = $(foreach dir,$(SRCPATH),$(wildcard $(dir)/*.c))

OBJS = $(patsubst %.c,%.o,$(SRCS))
DEPS = $(patsubst %.c,%.d,$(SRCS))

INCFLAGS = $(foreach dir,$(INCPATH),-I"$(dir)")
ALL_CFLAGS = $(CFLAGS) $(INCFLAGS)

# BNI configuration
BNI_ENABLED := $(shell grep -Eq \
    '^[[:space:]]*#define[[:space:]]+BE_USE_BNI_MODULE[[:space:]]+1([[:space:]]|$$)' \
    $(CONFIG) && echo 1)

BNI_STATIC_ENABLED := $(shell grep -Eq \
    '^[[:space:]]*#define[[:space:]]+BE_USE_STATIC_BNI[[:space:]]+1([[:space:]]|$$)' \
    $(CONFIG) && echo 1)

ifeq ($(BNI_ENABLED),1)

    ifeq ($(OS),Windows_NT)
        BNI_PREFIX =
        BNI_SHARED_EXT = dll
    else
        BNI_PREFIX = lib
        UNAME_S := $(shell uname -s)

        ifeq ($(UNAME_S),Darwin)
            BNI_SHARED_EXT = dylib
        else
            BNI_SHARED_EXT = so
        endif

    endif

    ifeq ($(BNI_STATIC_ENABLED),1)
        BNI_EXT = a
        BNI_SHARED_FLAGS =
    else
        BNI_EXT = $(BNI_SHARED_EXT)

        ifeq ($(OS),Windows_NT)
            BNI_SHARED_FLAGS = -shared
        else
            ifeq ($(UNAME_S),Darwin)
                BNI_SHARED_FLAGS = -dynamiclib -undefined dynamic_lookup
            else
                BNI_SHARED_FLAGS = -shared
            endif
        endif
    endif

    BNI_CFLAGS = $(ALL_CFLAGS)

    ifneq ($(OS),Windows_NT)
        BNI_CFLAGS += -fPIC
    endif

    BNI_MODULES = \
        $(BNI_PREFIX)math-bni.$(BNI_EXT) \
        $(BNI_PREFIX)string-bni.$(BNI_EXT) \
        $(BNI_PREFIX)counter-bni.$(BNI_EXT)

    BNI_SOURCES = \
        examples/native/math_bni.c \
        examples/native/string_bni.c \
        examples/native/counter_bni.c

endif

# Main targets
.PHONY: all debug test install uninstall prebuild clean
.PHONY: bni-modules

all: $(TARGET)

ifeq ($(BNI_ENABLED),1)

all: bni-modules

bni-modules: $(BNI_MODULES)

ifeq ($(BNI_STATIC_ENABLED),1)

$(BNI_PREFIX)math-bni.a: examples/native/math_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) -c $< -o math-bni.o
	$(Q)ar rcs $@ math-bni.o

$(BNI_PREFIX)string-bni.a: examples/native/string_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) -c $< -o string-bni.o
	$(Q)ar rcs $@ string-bni.o

$(BNI_PREFIX)counter-bni.a: examples/native/counter_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) -c $< -o counter-bni.o
	$(Q)ar rcs $@ counter-bni.o

else

$(BNI_PREFIX)math-bni.$(BNI_EXT): examples/native/math_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) $(BNI_SHARED_FLAGS) $< -o $@

$(BNI_PREFIX)string-bni.$(BNI_EXT): examples/native/string_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) $(BNI_SHARED_FLAGS) $< -o $@

$(BNI_PREFIX)counter-bni.$(BNI_EXT): examples/native/counter_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) $(BNI_SHARED_FLAGS) $< -o $@

endif
endif

# Debug build
debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) $(DEBUG_FLAGS)" all

# Test build
test:
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS) $(TEST_FLAGS)" \
	        LFLAGS="$(LFLAGS) $(TEST_FLAGS)" all
	$(MSG) [Run Testcases...]
	$(Q)./$(TARGET) testall.be
	$(Q)find . -name '*.gcno' -o -name '*.gcda' | xargs -r rm -f

# Berry executable

STATIC_BNI_OBJECTS =

ifeq ($(BNI_ENABLED),1)
ifeq ($(BNI_STATIC_ENABLED),1)
STATIC_BNI_OBJECTS = examples/native/module.o
endif
endif

$(TARGET): $(OBJS) $(STATIC_BNI_OBJECTS) $(BNI_MODULES)
	$(MSG) [Linking...]
	$(Q)$(CC) $(OBJS) $(STATIC_BNI_OBJECTS) \
	    $(if $(and $(filter 1,$(BNI_ENABLED)),$(filter 1,$(BNI_STATIC_ENABLED))),$(BNI_MODULES)) \
	    $(LFLAGS) $(LIBS) -o $@

# Compile static BNI registration module
examples/native/module.o: examples/native/module.c
	$(MSG) [Compile] $<
	$(Q)$(CC) $(ALL_CFLAGS) -c $< -o $@

# Compile Berry sources
$(OBJS): %.o: %.c $(CONST_TAB)
	$(MSG) [Compile] $<
	$(Q)$(CC) -MM $(ALL_CFLAGS) -MT"$*.d" -MT"$*.o" $< > $*.d
	$(Q)$(CC) $(ALL_CFLAGS) -c $< -o $@

# Dependencies
-include $(DEPS)

# Generate Berry constant string table
$(GENERATE):
	$(Q)$(MKDIR) $(GENERATE)

$(CONST_TAB): $(GENERATE) $(SRCS) $(CONFIG)
	$(MSG) [Prebuild] generate resources
	$(Q)$(COC) -o $(GENERATE) $(SRCPATH) -c $(CONFIG)

# Install
install: $(TARGET)
	$(Q)$(MKDIR) $(DESTDIR)$(BINDIR)
	$(Q)cp $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

# Uninstall
uninstall:
	$(Q)$(RM) $(DESTDIR)$(BINDIR)/$(TARGET)

# Prebuild
prebuild: $(CONST_TAB)
	$(MSG) done

# Clean
clean:
	$(MSG) [Clean...]
	$(Q)$(RM) $(OBJS) $(DEPS) $(TARGET)
	$(Q)$(RM) $(GENERATE)/* berry.lib

ifeq ($(BNI_ENABLED),1)
	$(Q)$(RM) math-bni.o string-bni.o counter-bni.o examples/native/module.o
	$(Q)$(RM) $(BNI_MODULES)
endif

	$(MSG) done
