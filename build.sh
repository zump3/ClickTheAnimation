#!/bin/bash
# ClickTheAnimation 构建脚本
# 用法: bash build.sh [目标]
#   目标: test   编译并运行核心测试 (test_core + test_lua)
#         verify 编译并运行集成验证
#         all    编译主程序 + 所有测试
# 依赖: g++ (MinGW), gcc

set -e
cd "$(dirname "$0")"

LUA_SRC_DIR="third_party/lua-5.4.6/src"
SOL2_INC="third_party/sol2/include"
BUILD_DIR="build"
mkdir -p "$BUILD_DIR"

# 编译 Lua C 源码为 .o
# 关键：用 g++ 按 C++ 编译（__cplusplus 生效 → Lua 用 C++ throw 异常，与 sol2 兼容）。
# 同时 sol2 需要 SOL_USE_CXX_LUA（不用 extern "C"，用 C++ mangling 链接）。
# 若用 gcc 按 C 编译，Lua 退回 longjmp，与 C++ 异常混用导致栈损坏崩溃。
compile_lua() {
    for f in "$LUA_SRC_DIR"/*.c; do
        base=$(basename "$f" .c)
        case "$base" in
            lua|luac|onelua) continue ;;  # 跳过主程序，只编库
        esac
        g++ -O2 -static -x c++ -c "$f" -o "$BUILD_DIR/$base.o"
    done
}

compile_lua

LUA_OBJS=$(ls "$BUILD_DIR"/*.o | tr '\n' ' ')

# 静态链接 gcc/stdc++ 运行时，避免依赖外部 DLL（MinGW 环境 DLL 路径污染问题）
STATIC_FLAGS="-static -static-libgcc -static-libstdc++"
# sol2 使用 C++ 编译的 Lua（C++ mangling 链接，Lua 用 C++ 异常）
SOL_CXX="-DSOL_USE_CXX_LUA=1"
# 关键：涉及 sol2 的编译用 -O1（MinGW g++ 8.1 下 sol2 在 -O2 会触发优化 UB 导致崩溃）
LUA_OPT="-O1"

echo "=== 编译 test_core ==="
g++ -O2 -std=c++17 $STATIC_FLAGS test_core.cpp -o "$BUILD_DIR/test_core.exe"

echo "=== 编译 test_render_math ==="
g++ -O2 -std=c++17 $STATIC_FLAGS test_render_math.cpp -o "$BUILD_DIR/test_render_math.exe"

echo "=== 编译 test_package ==="
g++ -O2 -std=c++17 $STATIC_FLAGS test_package.cpp -o "$BUILD_DIR/test_package.exe"

echo "=== 编译 test_contract ==="
g++ -O2 -std=c++17 $STATIC_FLAGS test_contract.cpp -o "$BUILD_DIR/test_contract.exe"

echo "=== 编译 test_lua ==="
g++ $LUA_OPT -std=c++17 $STATIC_FLAGS $SOL_CXX -I"$SOL2_INC" -I"$LUA_SRC_DIR" \
    test_lua.cpp fx_lua_engine.cpp $LUA_OBJS \
    -o "$BUILD_DIR/test_lua.exe" -lm

echo "=== 编译主程序 ==="
g++ $LUA_OPT -mwindows -std=c++17 $STATIC_FLAGS $SOL_CXX -I"$SOL2_INC" -I"$LUA_SRC_DIR" \
    main.cpp fx_lua_engine.cpp $LUA_OBJS \
    -o ClickTheAnimation.exe -lgdiplus -lgdi32 -luser32 -lshell32 -lm

echo "=== 编译 verify ==="
g++ -O2 -std=c++17 $STATIC_FLAGS verify.cpp -o "$BUILD_DIR/verify.exe" -luser32

echo "构建完成。"
