CFLAGS      = -Wall -Wextra -std=c99 -pedantic-errors -O2
DEBUG_FLAGS = -O0 -g -DBE_DEBUG
TEST_FLAGS  = $(DEBUG_FLAGS) --coverage -fno-omit-frame-pointer -fsanitize=address -fsanitize=undefined
LIBS        = -lm
TARGET      = berry
CC          = gcc
MKDIR       = mkdir
LFLAGS      =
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
    CFLAGS    += -Wno-format
    LFLAGS    += -Wl,--out-implib,berry.lib
    TARGET    := $(TARGET).exe
    PYTHON    ?= python
    COC       := $(PYTHON) $(COC)
else
    CFLAGS    += -DUSE_READLINE_LIB
    LIBS      += -lreadline -ldl
    OS        := $(shell uname)

    ifeq ($(OS),Linux)
        LFLAGS += -Wl,--export-dynamic
    endif
endif

# Command output
ifneq ($(V),1)
    Q = @
    MSG = @echo
else
    MSG = @true
endif

# Berry sources
SRCS     = $(foreach dir,$(SRCPATH),$(wildcard $(dir)/*.c))
OBJS     = $(patsubst %.c,%.o,$(SRCS))
DEPS     = $(patsubst %.c,%.d,$(SRCS))
INCFLAGS = $(foreach dir,$(INCPATH),-I"$(dir)")

# BNI configuration
BNI_ENABLED := $(shell grep -Eq '^[[:space:]]*#define[[:space:]]+BE_USE_BNI_MODULE[[:space:]]+1([[:space:]]|$$)' $(CONFIG) && echo 1)

ifeq ($(BNI_ENABLED),1)

ifeq ($(OS),Windows_NT)
    BNI_EXT          = dll
    BNI_PREFIX       =
    BNI_SHARED_FLAGS = -shared
else
    BNI_PREFIX = lib
    UNAME_S := $(shell uname -s)

    ifeq ($(UNAME_S),Darwin)
        BNI_EXT          = dylib
        BNI_SHARED_FLAGS = -dynamiclib -undefined dynamic_lookup
    else
        BNI_EXT          = so
        BNI_SHARED_FLAGS = -shared
    endif
endif

BNI_CFLAGS = $(CFLAGS) $(INCFLAGS)

ifneq ($(OS),Windows_NT)
    BNI_CFLAGS += -fPIC
endif

BNI_MODULES = \
    $(BNI_PREFIX)std-bni.$(BNI_EXT) \
    $(BNI_PREFIX)math-bni.$(BNI_EXT) \
    $(BNI_PREFIX)string-bni.$(BNI_EXT) \
    $(BNI_PREFIX)counter-bni.$(BNI_EXT)

.PHONY: bni-modules

all: bni-modules

bni-modules: $(BNI_MODULES)

$(BNI_PREFIX)std-bni.$(BNI_EXT): examples/native/std_bni.c
	$(MSG) [BNI] Building $@
	$(Q)$(CC) $(BNI_CFLAGS) $(BNI_SHARED_FLAGS) $< -o $@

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

# Main targets
.PHONY: all debug test install uninstall prebuild clean

all: $(TARGET)

debug: CFLAGS += $(DEBUG_FLAGS)
debug: all

test: CFLAGS += $(TEST_FLAGS)
test: LFLAGS += $(TEST_FLAGS)
test: all
	$(MSG) [Run Testcases...]
	$(Q)./testall.be
	$(Q)$(RM) */*.gcno */*.gcda

# Berry executable
$(TARGET): $(OBJS)
	$(MSG) [Linking...]
	$(Q)$(CC) $(OBJS) $(LFLAGS) $(LIBS) -o $@
	$(MSG) done

# Compile Berry sources
$(OBJS): %.o: %.c
	$(MSG) [Compile] $<
	$(Q)$(CC) -MM $(CFLAGS) $(INCFLAGS) -MT"$*.d" -MT"$(<:.c=.o)" $< > $*.d
	$(Q)$(CC) $(CFLAGS) $(INCFLAGS) -c $< -o $@

# Dependencies
sinclude $(DEPS)

# Generate Berry constant string table
$(OBJS): $(CONST_TAB)

$(CONST_TAB): $(GENERATE) $(SRCS) $(CONFIG)
	$(MSG) [Prebuild] generate resources
	$(Q)$(COC) -o $(GENERATE) $(SRCPATH) -c $(CONFIG)

$(GENERATE):
	$(Q)$(MKDIR) $(GENERATE)

# Install
install:
	$(Q)mkdir -p $(DESTDIR)$(BINDIR)
	$(Q)cp $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

# Uninstall
uninstall:
	$(Q)$(RM) $(DESTDIR)$(BINDIR)/$(TARGET)

# Prebuild
prebuild: $(GENERATE)
	$(MSG) [Prebuild] generate resources
	$(Q)$(COC) -o $(GENERATE) $(SRCPATH) -c $(CONFIG)
	$(MSG) done

# Clean
clean:
	$(MSG) [Clean...]
	$(Q)$(RM) $(OBJS) $(DEPS) $(GENERATE)/* berry.lib
ifeq ($(BNI_ENABLED),1)
	$(Q)$(RM) $(BNI_MODULES)
endif
	$(MSG) done