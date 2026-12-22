# RANC simulator (C11)
#   make            -> build/ranc_sim
#   make test       -> build ranc_sim, chay moi tests/test_*.c va tests/test_cli.sh
#   make clean
# Kiem tra bo nho:
#   make test CFLAGS="-std=c11 -O1 -g -fsanitize=address,undefined"
#   (hoac viet tat: make test SAN=1)
#
# CFLAGS co the ghi de tu dong lenh; cac co canh bao (WARN) va duong dan
# include (CPPFLAGS) luon duoc them vao. Doi co -> tu dong build lai.

CC       ?= gcc
CFLAGS   ?= -std=c11 -O2 -g
LDFLAGS  ?=
LDLIBS   ?= -lm
WARN     := -std=c11 -Wall -Wextra -Werror -pedantic
CPPFLAGS := -Iinclude -Ithird_party/cjson
BUILD    ?= build

ifeq ($(SAN),1)
  override CFLAGS := -std=c11 -O1 -g -fno-omit-frame-pointer \
                     -fsanitize=address,undefined
endif

ALL_CFLAGS := $(CFLAGS) $(WARN)

ifeq ($(OS),Windows_NT)
  EXE := .exe
else
  EXE :=
endif

LIB_SRCS  := $(filter-out src/main.c,$(wildcard src/*.c))
LIB_OBJS  := $(patsubst src/%.c,$(BUILD)/obj/%.o,$(LIB_SRCS)) \
             $(BUILD)/obj/cJSON.o
MAIN_OBJ  := $(BUILD)/obj/main.o
TEST_SRCS := $(wildcard tests/test_*.c)
TEST_BINS := $(patsubst tests/%.c,$(BUILD)/tests/%$(EXE),$(TEST_SRCS))
HEADERS   := $(wildcard include/*.h) tests/test_util.h third_party/cjson/cJSON.h
SIM       := $(BUILD)/ranc_sim$(EXE)

# Ghi lai bo co hien tai; neu khac lan truoc thi file nay doi -> build lai.
FLAGS_STAMP := $(BUILD)/.flags
FLAGS_NOW   := $(CC) $(CPPFLAGS) $(ALL_CFLAGS) $(LDFLAGS) $(LDLIBS)
$(shell mkdir -p $(BUILD) && (echo '$(FLAGS_NOW)' | cmp -s - $(FLAGS_STAMP) \
        || echo '$(FLAGS_NOW)' > $(FLAGS_STAMP)))

# Sanitizer: dung ngay o loi dau tien de make test bao that bai.
export UBSAN_OPTIONS := halt_on_error=1:print_stacktrace=1
export ASAN_OPTIONS  := halt_on_error=1

.PHONY: all test clean

all: $(SIM)

$(SIM): $(MAIN_OBJ) $(LIB_OBJS)
	$(CC) $(ALL_CFLAGS) $^ $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD)/obj/%.o: src/%.c $(HEADERS) $(FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) -c $< -o $@

$(BUILD)/obj/cJSON.o: third_party/cjson/cJSON.c third_party/cjson/cJSON.h $(FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) -c $< -o $@

$(BUILD)/tests/%$(EXE): tests/%.c $(LIB_OBJS) $(HEADERS) $(FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) $< $(LIB_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

# make test build ca build/ranc_sim, chay moi test C roi tests/test_cli.sh.
test: $(SIM) $(TEST_BINS)
	@fail=0; \
	for t in $(TEST_BINS); do \
	  ./$$t || { echo "THAT BAI: $$t"; fail=1; }; \
	done; \
	sh tests/test_cli.sh ./$(SIM) || { echo "THAT BAI: tests/test_cli.sh"; fail=1; }; \
	if [ $$fail -eq 0 ]; then echo "TAT CA TEST DEU QUA"; else exit 1; fi

clean:
	rm -rf build
