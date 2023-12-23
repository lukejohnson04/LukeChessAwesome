CC = gcc
LDFLAGS += -lpthread

TARGET = chess
SRCS = $(wildcard *.c)
OBJS = $(SRCS:.c=.o)

# Default build type
BUILD_TYPE ?= release

# Flags for different build types
CFLAGS_common = -Wall -Wextra
CFLAGS_debug = $(CFLAGS_common) -g -fsanitize=undefined
CFLAGS_asan = $(CFLAGS_common) -fsanitize=address -fno-omit-frame-pointer -Wno-format-security
CFLAGS_profile = $(CFLAGS_common) -O2 -march=native -g -flto
CFLAGS_release = $(CFLAGS_common) -O3 -march=native -s -flto

# Assign flags based on build type
ifeq ($(BUILD_TYPE), debug)
    CFLAGS = $(CFLAGS_debug)
    LDFLAGS += $(CFLAGS_debug)
endif
ifeq ($(BUILD_TYPE), asan)
    CFLAGS = $(CFLAGS_asan)
    LDFLAGS += $(CFLAGS_asan)
endif
ifeq ($(BUILD_TYPE), profile)
    CFLAGS = $(CFLAGS_profile)
    LDFLAGS += $(CFLAGS_profile)
endif
ifeq ($(BUILD_TYPE), release)
    CFLAGS = $(CFLAGS_release)
    LDFLAGS += $(CFLAGS_release)
endif

# Targets
$(TARGET): $(OBJS)
	$(CC) -o $(TARGET) $(OBJS) $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@


ifdef OS
   RM = del /Q
   FixPath = $(subst /,\,$1)
else
   ifeq ($(shell uname), Linux)
      RM = rm -f
      FixPath = $1
   endif
endif


clean:
	$(RM) $(TARGET) $(OBJS)

# Phony targets for different build types
.PHONY: debug asan profile release

debug:
	$(MAKE) BUILD_TYPE=debug

asan:
	$(MAKE) BUILD_TYPE=asan

profile:
	$(MAKE) BUILD_TYPE=profile

release:
	$(MAKE) BUILD_TYPE=release