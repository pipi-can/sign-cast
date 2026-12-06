# 编译并跑一行 JSON 的自检。产物在 build/。需要 libjson-c-dev 和 pkg-config。
CC = gcc
BUILD = build
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L
JSON_CFLAGS := $(shell pkg-config --cflags json-c)
JSON_LIBS := $(shell pkg-config --libs json-c)

ifeq ($(JSON_LIBS),)
$(error 没有找到 json-c。请先安装 pkg-config 和 libjson-c-dev)
endif

.PHONY: test clean

test: $(BUILD)/json_line_test
	./$(BUILD)/json_line_test

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/json_line_test: json_line_test.c json_line.c json_line.h | $(BUILD)
	$(CC) $(CFLAGS) $(JSON_CFLAGS) -o $@ json_line_test.c json_line.c $(JSON_LIBS)

clean:
	rm -rf $(BUILD) json_line_test.conf
