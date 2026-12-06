# 编译设备后台。产物在本目录的 build/。需要 libjson-c-dev 和 pkg-config。
CC = gcc
BUILD = build
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -I../../protocol
JSON_CFLAGS := $(shell pkg-config --cflags json-c)
JSON_LIBS := $(shell pkg-config --libs json-c)

ifeq ($(JSON_LIBS),)
$(error 没有找到 json-c。请先安装 pkg-config 和 libjson-c-dev)
endif

.PHONY: all clean

all: $(BUILD)/signcast-agent

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/signcast-agent: $(BUILD)/main.o $(BUILD)/json_line.o | $(BUILD)
	$(CC) -o $@ $(BUILD)/main.o $(BUILD)/json_line.o $(JSON_LIBS)

$(BUILD)/main.o: main.c ../../protocol/json_line.h | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ main.c

$(BUILD)/json_line.o: ../../protocol/json_line.c ../../protocol/json_line.h | $(BUILD)
	$(CC) $(CFLAGS) $(JSON_CFLAGS) -c -o $@ ../../protocol/json_line.c

clean:
	rm -rf $(BUILD)
