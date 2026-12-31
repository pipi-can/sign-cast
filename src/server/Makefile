# GCC 8 的 std::filesystem 需要 C++17，并在链接时加 libstdc++fs
CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -g -O2
DEPFLAGS := -MMD -MP
LDLIBS := -lstdc++fs -pthread

BUILD_DIR := build
OBJ_DIR := $(BUILD_DIR)/obj
AUTO_GEN := $(BUILD_DIR)/auto_gen
BIN_DIR := $(BUILD_DIR)/bin

GLOBAL_DIR := $(abspath $(CURDIR)/../_global)

BIN 	:= $(BIN_DIR)/signcast-server

DEFAULT_CONF_H := default_config.h
TEMPLATE_SERVER_CONFIG := ./template_server.conf

VERSION_H := version.h
VERSION_JSON := ./VERSION.json

DEFAULT_CONF := $(AUTO_GEN)/$(DEFAULT_CONF_H)
VERSION_GEN := $(AUTO_GEN)/$(VERSION_H)

SERVER_SRCS := $(shell find src -name '*.cpp')
GLOBAL_SRCS := $(shell find $(GLOBAL_DIR) -name '*.cpp')

SERVER_OBJS := $(patsubst src/%.cpp,$(OBJ_DIR)/server/%.o,$(SERVER_SRCS))
GLOBAL_OBJS := $(patsubst $(GLOBAL_DIR)/%.cpp,$(OBJ_DIR)/global/%.o,$(GLOBAL_SRCS))

OBJS := $(SERVER_OBJS) $(GLOBAL_OBJS)

DEPS := $(patsubst %.o,%.d,$(OBJS))
OBJ_DIRS := $(sort $(dir $(OBJS)))

.PHONY: all dirs clean 

all: $(BIN) 

dirs: 
	mkdir -p $(AUTO_GEN) $(OBJ_DIRS) $(BIN_DIR)


$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

$(OBJ_DIR)/server/%.o: src/%.cpp $(DEFAULT_CONF) $(VERSION_GEN) | dirs 
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ_DIR)/global/%.o: $(GLOBAL_DIR)/%.cpp | dirs 
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

$(DEFAULT_CONF): $(TEMPLATE_SERVER_CONFIG) | dirs 
	mkdir -p $(AUTO_GEN) # 生成自动生成目录
	@echo '#pragma once' > $@  # 生成文件守卫清空并写进目标文件
	@echo 'const char kDefaultConfig[] = R"(' >> $@
	@cat $(TEMPLATE_SERVER_CONFIG) >> $@
	@echo '' >> $@
	@echo ')";' >> $@
	@echo '[Auto Gen]: generate $(DEFAULT_CONF_H) success'

$(VERSION_GEN): $(VERSION_JSON) | dirs
	mkdir -p $(AUTO_GEN)
	@echo '#pragma once' > $@
	@echo 'const char kVersionInfo[] = R"(' >> $@
	@cat $(VERSION_JSON) >> $@
	@echo '' >> $@
	@echo ')";' >> $@
	@echo '[Auto Gen]: generate $(VERSION_H) success'

clean: 
	rm -rf $(BUILD_DIR)

-include $(DEPS)
