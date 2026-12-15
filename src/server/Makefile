# GCC 8 的 std::filesystem 需要 C++17，并在链接时加 libstdc++fs
CXXFLAGS += -std=c++17
LDLIBS += -lstdc++fs

AUTO_GEN := build/auto_gen

DEFAULT_CONF_H := default_config.h
TEMPLATE_SERVER_CONFIG := ./template_server.conf

$(AUTO_GEN)/$(DEFAULT_CONF_H): $(TEMPLATE_SERVER_CONFIG)
	mkdir -p $(AUTO_GEN) # 生成自动生成目录
	@echo '#pragma once' > $@  # 生成文件守卫清空并写进目标文件
	@echo 'const char kDefaultConfig[] = R"(' >> $@
	@cat $(TEMPLATE_SERVER_CONFIG) >> $@
	@echo '' >> $@
	@echo ')";' >> $@
	echo '[Auto Gen]: generate $(DEFAULT_CONF_H) success'



