# ClickTheAnimation 项目交接文档

> 生成日期：2026-12-08
> 适用对象：接手本项目的开发者
> 配套文档：`AGENTS.md`（协作硬规则，动手前必读）、`docs/decisions-custom-effects.md`（设计决策与踩坑全记录）

---

## 1. 项目是什么

Windows 全局鼠标点击特效程序。用户点击鼠标任意位置时，屏幕上弹出视觉特效（涟漪、粒子、拖尾，或用户用 Lua 脚本自定义的特效）。

产品由**两个独立进程**组成：

| 进程 | 程序 | 职责 | 生命周期 |
|---|---|---|---|
| 引擎 | `ClickTheAnimation.exe` | 后台常驻，全局鼠标钩子 + GDI+ 分层窗口渲染，托盘只留「退出」 | 开机自启 / 常驻 |
| 设置器 | `settings/EffectEditor/bin/.../EffectEditor.exe` | 可视化编辑特效包、引擎参数、导入导出 | 按需打开，用完即关 |

两进程**松耦合**：不通信、不互相依赖。设置器只写文件，引擎只轮询文件。

---

## 2. 技术栈与依赖

| 层 | 技术 | 版本 / 说明 |
|---|---|---|
| 引擎 | C++17 + Win32 API + GDI+ | MinGW g++ 8.1（`C:/MinGW/mingw64`） |
| 脚本 | Lua 5.4.6 + sol2 v3.3.0 | 源码内置于 `third_party/`，纯头文件绑定 |
| 设置器 | C# WinForms | `net8.0-windows`，需 **.NET SDK**（本机装的是 11.0.100，可编译 net8.0 目标） |
| 构建 | `bash build.sh` | 静态链接，一键编译主程序 + 4 套单测 + verify |
| 持久化 | `config.ini`（UTF-8 无 BOM）+ `effects/` 目录 | 两进程唯一通信媒介 |

---

## 3. 目录结构与关键文件

```
ClickTheAnimation/
├── AGENTS.md                      # 协作硬规则：改动后必须跑测试 + Git 提交
├── build.sh                       # 统一构建脚本（含 Lua 编译的关键参数）
├── ClickTheAnimation.exe          # 引擎产物
├── config.ini                     # 引擎配置（设置器写入，引擎轮询读取）
│
├── click_core.h                   # 核心纯逻辑：Config/Effect/进度计算/applyCommand/取色
├── main.cpp                       # 引擎：钩子、渲染循环、托盘、配置轮询、包管理
├── fx_cmds.h                      # Lua 命令原语定义（Pulse/Particle/Trail/Glow）
├── fx_lua_engine.h/.cpp           # Lua 引擎：加载脚本 → 触发 on_click → 收集命令
├── fx_render_math.h               # 渲染数学纯函数（缓动/多层环/粒子尾迹/光晕渐变）
├── fx_package.h                   # 特效包解析 + FileStamp 指纹（热加载）
├── sparkle.h                      # 星芒闪光层（代码烘焙米字星芒位图缓存 + 渲染，与粒子解耦）
│
├── test_core.cpp                  # 核心逻辑单测
├── test_render_math.cpp           # 渲染数学单测
├── test_package.cpp               # 特效包单测
├── test_lua.cpp                   # Lua 引擎单测
├── verify.cpp                     # 集成验证：启动引擎并检查窗口可见/脚本加载
│
├── effects/                       # 特效包目录（一个包 = 一个子目录）
│   ├── demo/                      # 示例：涟漪波纹
│   ├── gold-burst/                # 示例：金色爆裂
│   └── purple-ring/               # 示例：紫色光环（当前 config.ini 激活）
│       ├── manifest.json          # name/author/version/description
│       └── effect.lua             # on_click(x,y) + emit_* 命令
│
├── settings/
│   ├── EffectEditor/
│   │   ├── Program.cs             # 设置器入口
│   │   ├── MainForm.cs            # 主界面：两页 Tab + 预览画布 + 菜单/状态栏
│   │   ├── FxGenerator.cs         # 纯逻辑：命令列表+包信息 → effect.lua/manifest.json
│   │   ├── FxImporter.cs          # 纯逻辑：.fxp 解压导入（含路径穿越防护）
│   │   ├── FxExporter.cs          # 纯逻辑：特效包目录 → .fxp（zip）
│   │   ├── ConfigIo.cs            # 纯逻辑：读写引擎 config.ini
│   │   └── EffectEditor.csproj    # net8.0-windows
│   └── EffectEditor.Tests/Program.cs  # C# 单测（控制台程序，退出码 0=通过）
│
└── docs/
    ├── decisions-custom-effects.md   # 全部设计决策与踩坑（强烈建议接手先读）
    └── PROJECT_HANDOVER.md           # 本文档
```

---

## 4. 构建与验证流程

**引擎侧**（在项目根目录）：

```bash
bash build.sh
./build/test_core.exe
./build/test_render_math.exe
./build/test_package.exe
./build/test_lua.exe
./build/verify.exe ClickTheAnimation.exe
```

五项全过才算完成。**注意**：引擎常驻运行时 `ClickTheAnimation.exe` 被占用，`build.sh` 会报 `Permission denied`。需先退出托盘中的引擎（或结束进程）再编译。

**设置器侧**：

```bash
cd settings/EffectEditor && dotnet build
cd ../EffectEditor.Tests && dotnet run
```

**当前测试规模**：

| 测试 | 断言数 |
|---|---|
| test_core | 51 |
| test_render_math | 47 |
| test_package | 27 |
| test_lua | 11 |
| verify | 集成验证（窗口可见 + 脚本加载） |
| C# EffectEditor.Tests | 99 |

---

## 5. 核心机制

### 5.1 渲染链路

```
鼠标点击 → WH_MOUSE_LL 全局钩子（独立线程）→ 加入 g_effects 队列
        → WM_TIMER 每帧 → RenderFrame → UpdateLayeredWindow（per-pixel alpha）
```

特效窗口是 `WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST` 的 `WS_POPUP` 全屏窗口。

### 5.2 配置热加载

```
设置器写 config.ini → 引擎 checkConfigReload 每 0.5s 比对文件指纹（mtime+size）
        → 变化则 loadConfig → 同步自启注册表 + 按需重载特效包
```

`config.ini` 字段顺序（引擎 `fscanf` 格式串严格依赖此顺序）：

```
effect, color, size, speed, particle, opacity, autostart, enabled, package, customR, customG, customB
```

颜色取值：`0青 1金 2紫 3红 4白 5自定义`。`color=5` 时用末尾 `customR/G/B` 三个字段（0-255）。旧配置只有前 9 行时，自定义 RGB 回退默认值（190,140,255），完全兼容。

### 5.3 特效包热加载

```
effects/<id>/effect.lua 变化 → 引擎每 0.5s 比对 FileStamp（mtime + size）
        → 变化则 reloadEffects → 重新扫描并激活当前包
```

### 5.4 特效包格式（.fxp）

本质是 zip，内部结构：

```
<包id>/
├── manifest.json
├── effect.lua
└── assets/        （可选，任意二进制文件）
```

导入器 `FxImporter` 先全量读入内存校验路径安全再落盘；导出器 `FxExporter` 与之互为逆操作，round-trip 测试保证闭环。

---

## 6. 功能完成度

| 阶段 | 内容 | 状态 |
|---|---|---|
| P1 | Lua 引擎内核 + 接入主程序 | ✅ 完成 |
| P2 | 渲染打磨 + 单测 | ✅ 完成 |
| P3 | 特效包格式 + 多包切换 + 热加载 + 导入导出 | ✅ 完成 |
| P4 | C# WinForms 设置器 + 引擎设置迁移 | ✅ 完成 |
| P5 | 分发（Inno Setup 安装包 `dist/setup.iss`） | ✅ 完成 |

已实现的用户可见能力：

- Lua 自定义特效包（唯一特效来源，无内置特效）
- 7 种 Lua 命令图元：Pulse / Particle / Trail / Glow / **Petal（樱花花瓣）** / **Ring（旋转光环）** / **Text（文字）**
- 特效包生成、导入（.fxp）、导出（.fxp）
- 开机自启、启用/禁用特效、**暂停/继续**、单实例保护
- **发光渲染**：径向渐变辉光 + 白芯颜色分级（通透发光，见 `fx_render_math.h` 的 `radialFalloff`/`colorGrade`/`easeOutQuint`）
- **星芒闪光**：点击瞬间叠加米字星芒爆闪（`sparkle.h` 代码烘焙位图缓存，与粒子/光环解耦，默认关闭）
- 全部设置集中在设置器，托盘只留「暂停/退出」
- 配置与脚本均 0.5s 内热加载生效

---

## 7. 需人工验证的行为（无法自动化）

按照 `AGENTS.md` 的约定，以下行为单测覆盖不到，交付时必须明确告知用户：

1. 托盘菜单的实际点击（现在只有「暂停/继续」和「退出」两项）
2. 开机自启的注册表实际写入（`HKCU\...\Run`）
3. 特效的实际视觉观感（预览画布复刻了引擎渲染，但不等同于真实屏幕叠加）
4. 设置器 GUI 按钮的实际交互（菜单、状态栏、颜色选择器、预览点击）
5. 自定义颜色的引擎实际渲染效果（`color=5` + `customR/G/B` 写入后，点击屏幕应显示自定义色）
6. **发光辉光观感**（径向渐变白芯是否够通透发光，需人工对照真实屏幕判断）
7. **星芒闪光观感**（点击瞬间的米字星芒是否够锐利、与粒子叠加是否自然，需人工对照真实屏幕判断）
8. **设置器暂停开关与预览发光**（引擎设置页「暂停特效」勾选后引擎应冻结特效；预览画布现已同步径向渐变白芯 + 星芒，需人工确认与真实屏幕一致）

---

## 8. Git 历史摘要

近期提交（新→旧）：

```
6ed54da  设置项全部迁移到设置器，托盘只留退出
da47309  新增三个可调参数：速度/粒子数量/透明度
45fa1b3  补强导入导出成对测试（round-trip闭环）
9831ea4  P3完成：导出功能（特效包打包成.fxp）
34b8f4d  P4设置器编译跑通 + 导入功能
6a9d4e7  P4：特效设置器源码（C# WinForms 可视化向导）
bee523d  P3第三步：热加载；修复config读写fwscanf %ls段错误
ce469cb  P3前两步：特效包格式+多特效切换
04628a9  P2: 渲染打磨——抽取fx_render_math.h
8854569  P1收尾：Lua引擎接入主程序hook回调
0c7eeeb  P1: Lua引擎内核（sol2+命令原语层）
d0d761b  修复托盘菜单不响应：去掉TPM_RETURNCMD
b443eed  第二版：三种特效+配置持久化+开机自启
575625b  修复特效不显示：ShowWindow(SW_SHOWNA)
```

提交信息风格：中文，说明「改了什么」。遵循 `AGENTS.md` 第 2 条——每次改动通过测试后立即提交，不要攒着。

---

## 9. 交接检查清单

接手人可按此顺序快速上手：

- [ ] 读 `AGENTS.md`（硬规则）+ `docs/decisions-custom-effects.md`（踩坑全记录）
- [ ] `bash build.sh` 编译，跑通六项测试（`test_core` / `test_render_math` / `test_package` / `test_contract main.cpp` / `test_lua` / `verify`）
- [ ] 启动一次引擎，确认托盘只有「暂停/退出」
- [ ] 启动设置器，确认两页 Tab、菜单、状态栏、颜色选择器正常
- [ ] 手动验证第 7 节列出的行为
