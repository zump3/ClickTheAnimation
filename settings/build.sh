#!/bin/bash
# 特效设置器（C# WinForms）构建脚本
# 前置：已安装 .NET 8 SDK（本机需手动安装，只有 runtime 不够）
# 用法: bash build.sh [test]
#   无参数: 编译设置器 + 单测
#   test   : 只跑生成器单测
set -e
cd "$(dirname "$0")"

echo "=== 检查 .NET SDK ==="
if ! dotnet --version >/dev/null 2>&1; then
    echo "错误：未检测到 .NET SDK（只有 runtime 无法编译）。"
    echo "请先安装 .NET 8 SDK：https://dotnet.microsoft.com/download"
    exit 1
fi

echo "=== 编译生成器单测并运行 ==="
dotnet run --project EffectEditor.Tests/EffectEditor.Tests.csproj -c Release

if [ "$1" = "test" ]; then
    exit 0
fi

echo "=== 编译设置器 ==="
dotnet build EffectEditor/EffectEditor.csproj -c Release

echo "构建完成。产物在 EffectEditor/bin/Release/net8.0-windows/EffectEditor.exe"
