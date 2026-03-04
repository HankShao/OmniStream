# ======================================================
# OmniStream Project Makefile (Dynamic Library Version)
# ======================================================

# 1.配置编译器
CXX := arm-himix410-linux-g++
# 编译动态库必须添加 -fPIC
CXXFLAGS := -std=c++11 -Wall -O2 -g -pthread -fPIC

# 2.目录定义
SRC_DIR      := ./src
CORE_DIR     := $(SRC_DIR)/core
PROTO_DIR    := $(SRC_DIR)/protocols
RTSP_DIR     := $(SRC_DIR)/protocols/rtsp
ONVIF_DIR    := $(SRC_DIR)/protocols/onvif
EXAMPLE_DIR  := examples
OBJ_DIR      := obj
# 包含路径设置
INCLUDES := -I./include -I$(SRC_DIR)/common -I$(SRC_DIR)/core -I$(SRC_DIR)/protocols

# 3.源文件定义
# Core 引擎源文件
CORE_SRCS  := $(wildcard $(CORE_DIR)/*.cpp)
# Protocols 源文件
PROTO_SRCS := $(wildcard $(PROTO_DIR)/*.cpp) $(wildcard $(RTSP_DIR)/*.cpp) $(wildcard $(ONVIF_DIR)/*.cpp)
#实例源文件
DEMO_SRCS  := $(EXAMPLE_DIR)/main.cpp

#4. 对象文件定义 （将 .cpp 映射到 obj 目录下的 .o）
CORE_OBJS  := $(CORE_SRCS:%.cpp=$(OBJ_DIR)/%.o)
PROTO_OBJS := $(PROTO_SRCS:%.cpp=$(OBJ_DIR)/%.o)
DEMO_OBJS  := $(DEMO_SRCS:%.cpp=$(OBJ_DIR)/%.o)

#5. 目标定义
LIB_TARGET  := libOmniStream.so
DEMO_TARGET := omni_demo
PREFIX ?= ./release
# =======================================================
# 编译规则
# =======================================================

.PHONY: all clean directories

# 默认编译动态库和演示程序
all: directories $(LIB_TARGET) $(DEMO_TARGET)

directories:
	@mkdir -p $(OBJ_DIR)/$(CORE_DIR)
	@mkdir -p $(OBJ_DIR)/$(PROTO_DIR)
	@mkdir -p $(OBJ_DIR)/$(RTSP_DIR)
	@mkdir -p $(OBJ_DIR)/$(ONVIF_DIR)
	@mkdir -p $(OBJ_DIR)/$(EXAMPLE_DIR)

# 生成动态库
$(LIB_TARGET): $(CORE_OBJS) $(PROTO_OBJS)
	@echo "[LD] Creating Shared Library: $@"
	@$(CXX) -shared -o $@ $^ $(CXXFLAGS) $(INCLUDES)

# 生产演示程序
# -L. -lOmniStream 指向当前目录的动态库
# -Wl,-rpath,./ 告诉程序运行在当前目录找.so文件，无需设置LD_LIBRARY_PATH
$(DEMO_TARGET): $(DEMO_OBJS) $(LIB_TARGET)
	@echo "[LD] Linking Demo against Shared Lib: $@"
	@$(CXX) $(CXXFLAGS) -o $@ $(DEMO_OBJS) -L. -lOmniStream -Wl,-rpath,./

# 安装/发布：提取外部所需的发布文件
publish:$(LIB_TARGET)
	@echo "[PUBLISH] Collecting public files int $(PREFIX)"
	@mkdir -p $(PREFIX)/include
	@mkdir -p $(PREFIX)/lib
	@cp include/*.h $(PREFIX)/include/
	@cp $(LIB_TARGET) $(PREFIX)/lib/
	@echo "Doen. You can now use $(PREFIX) as your SDK."

# 模拟外部调用编译Demo
demo:
	@$(CXX) $(CXXFLAGS) $(DEMO_SRCS) -I$(PREFIX)/include -L$(PREFIX)/lib -lOmniStream -Wl,-rpath,$(PREFIX)/lib -o $(DEMO_TARGET)

# 编译源文件
$(OBJ_DIR)/%.o:%.cpp
	@echo "[CXX] Compiling (fPIC): $<"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

#清理
clean:
	@echo "[CLEAN] Removing objects and library files"
	@rm -rf $(OBJ_DIR) $(LIB_TARGET) $(DEMO_TARGET)

help:
	@echo "Usage:"
	@echo "    make         - Build libOmniStream.so and demo"
	@echo "    make clean   - Remove build artifacts"
	@echo "    make publish - Publish a release SDK"
	@echo "    make demo    - Build demo using release SDK"
