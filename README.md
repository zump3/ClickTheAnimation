# ClickTheAnimation

Windows 全局鼠标点击特效程序。点击鼠标任意位置，屏幕上弹出炫酷的视觉特效（樱花、粒子、光环等），可自由切换和自定义。

## 功能特性

- **全局鼠标钩子**：捕获桌面任意位置的点击，即时播放特效
- **分层透明窗口**：特效叠加在屏幕上，不干扰鼠标操作
- **9 款内置特效包**：樱花、涟漪、光环、爆裂等（见下方列表）
- **Lua 脚本特效**：特效包由 Lua 脚本定义（`effects/<id>/effect.lua`），可自由扩展
- **热加载**：修改特效脚本或配置后约 0.5 秒内自动生效，无需重启
- **开机自启**、启用/禁用、暂停/继续
- **多显示器支持**：覆盖整个虚拟桌面，适配 per-monitor DPI 缩放
- **单实例保护**：避免重复启动导致钩子叠加、特效重复

## 特效包

| 特效包 | 说明 |
|---|---|
| `sakura` | 樱花飘落（默认） |
| `demo` | 涟漪波纹 |
| `gold-burst` | 金色爆裂 |
| `green-ring` | 绿色光环 |
| `ink-wash` | 水墨晕染 |
| `purple-ring` | 紫色光环 |
| `red-burst` | 红色爆裂 |
| `star-dust` | 星尘 |
| `warm-glow` | 暖白光晕 |

## 架构

由两个独立进程组成，松耦合（通过 `config.ini` 文件通信）：

| 进程 | 程序 | 职责 |
|---|---|---|
| 引擎 | `ClickTheAnimation.exe` | 后台常驻，全局鼠标钩子 + GDI+ 分层窗口渲染 |
| 设置器 | `settings/EffectEditor/` | C# WinForms，可视化编辑特效包与引擎参数 |

## 技术栈

- **引擎**：C++17 + Win32 API + GDI+（MinGW g++ 静态链接）
- **脚本**：Lua 5.4.6 + sol2（源码内置于 `third_party/`）
- **设置器**：C# WinForms（.NET 8）
- **打包**：Inno Setup 6（`dist/setup.iss`）

## 构建

前置：MinGW g++ 8.x（需在 PATH 中），bash 环境。

```bash
bash build.sh        # 编译主程序 + 全部单测
bash build.sh test   # 仅编译并运行核心测试
```

编译产物输出到 `build/`，主程序为 `ClickTheAnimation.exe`。

### 运行测试

```bash
./build/test_core.exe
./build/test_render_math.exe
./build/test_package.exe
./build/test_contract.exe main.cpp
./build/test_lua.exe
./build/verify.exe ClickTheAnimation.exe
```

六项测试全部通过（退出码 0）即视为可交付。

## 目录结构

```
ClickTheAnimation/
├── main.cpp                  # 引擎入口：钩子、渲染循环、托盘、配置轮询
├── render.h                  # 渲染层（Lua 命令 + 星芒）
├── fx_cmds.h                 # Lua 命令原语定义
├── fx_lua_engine.h/.cpp      # Lua 引擎：加载脚本 → 触发 on_click → 收集命令
├── fx_package.h              # 特效包解析 + 热加载指纹
├── fx_render_math.h          # 渲染数学纯函数
├── sparkle.h                 # 星芒闪光层
├── mouse_hook.h              # 全局鼠标钩子线程
├── screen_geometry.h         # DPI 感知 + 虚拟桌面几何
├── build.sh                  # 统一构建脚本
├── effects/                  # 特效包（一个包 = 一个子目录）
├── settings/EffectEditor/    # C# 设置器
├── third_party/              # Lua 5.4.6 + sol2（源码内置，保证可复现构建）
└── dist/setup.iss            # Inno Setup 打包脚本
```

## 自定义特效

每个特效包是一个目录，包含：

- `manifest.json` — 包元信息（名称、描述、作者）
- `effect.lua` — 特效脚本，定义 `on_click(x, y)` 函数，通过 `emit_particle` / `emit_glow` / `emit_ring` 等原语输出绘图命令

参考 `effects/sakura/effect.lua` 即可上手。

## 许可证

本项目代码采用 MIT License。

`third_party/` 中的第三方依赖保留各自许可证：

- Lua 5.4.6 — MIT License
- sol2 — MIT License
