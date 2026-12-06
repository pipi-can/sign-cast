# 编译服务端。产物在 build/。需要 libjson-c-dev 和 pkg-config。
# 源码按职责分开放：util 是工具，net 是网络，剩下的是这个程序自己的流程。
CC = gcc
CXX = g++
BUILD = build
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -I../protocol
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -I. -I../protocol
JSON_CFLAGS := $(shell pkg-config --cflags json-c)
JSON_LIBS := $(shell pkg-config --libs json-c)
CPP_SRCS = main.cpp ServerConfig.cpp DeviceSession.cpp Server.cpp util/LineBuffer.cpp net/Epoll.cpp net/TcpListener.cpp
CPP_OBJS = $(patsubst %.cpp,$(BUILD)/%.o,$(CPP_SRCS))
HDRS = util/FileDescriptor.h util/Console.h util/LineBuffer.h net/Epoll.h net/TcpListener.h ServerConfig.h DeviceSession.h Server.h

ifeq ($(JSON_LIBS),)
$(error 没有找到 json-c。请先安装 pkg-config 和 libjson-c-dev)
endif

.PHONY: all clean

all: $(BUILD)/signcast-server

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/signcast-server: $(CPP_OBJS) $(BUILD)/json_line.o | $(BUILD)
	$(CXX) -o $@ $(CPP_OBJS) $(BUILD)/json_line.o $(JSON_LIBS)

$(BUILD)/%.o: %.cpp $(HDRS) | $(BUILD)
	mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/json_line.o: ../protocol/json_line.c ../protocol/json_line.h | $(BUILD)
	$(CC) $(CFLAGS) $(JSON_CFLAGS) -c -o $@ ../protocol/json_line.c

clean:
	rm -rf $(BUILD)
