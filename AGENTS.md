# AGENTS.md

本项目的协作约定。任何 AI/agent 修改代码前必须先读本文件。

## 项目是什么

Windows 全局鼠标点击特效程序：分层透明窗口 + 全局鼠标钩子，每次点击在屏幕上播放一段特效。

- **引擎**（C++17 + Win32/GDI+ + Lua 5.4.6/sol2）：`main.cpp` + 各 `*.h` 模块，编译产物 `ClickTheAnimation.exe`。
- **特效**：Lua 脚本 `effects/<id>/effect.lua`，定义 `on_click(x, y)`，通过 `emit_*` 原语输出绘图命令。**这是唯一特效来源，没有内置特效。**
- **设置器**（C# WinForms）：`settings/EffectEditor/`，通过写 `config.ini` 与引擎松耦合。

## 强制规则

1. **改程序后先测试再交付**：`bash build.sh` 编译，再跑通六项测试全部通过才算完成：
   `test_core` `test_render_math` `test_package` `test_contract main.cpp` `test_lua` `verify ClickTheAnimation.exe`。
   任何一项失败先修好，别只说「改好了」。
2. **通过测试后立即提交 Git**，不要攒着；提交信息说明改了什么。
3. **改行为就同步改测试**，把「用户感受得到的行为」守住；测不到的（托盘点击、自启写注册表、特效观感）交付时明确列出，见 `docs/MANUAL_VERIFY_CHECKLIST.md`。

## 本项目特有的坑（写代码前先看）

- 特效窗口是 `WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST` 的 `WS_POPUP` 全屏窗口，**创建后必须 `ShowWindow(hwnd, SW_SHOWNA)`**，否则特效画不出来（最大的坑）。
- **不要** `SetLayeredWindowAttributes`（与 `UpdateLayeredWindow` 互斥，破坏 per-pixel alpha）。
- 托盘菜单 `TrackPopupMenu` **绝不能加 `TPM_RETURNCMD`**，否则菜单项不发 `WM_COMMAND` 全部失效。
- 不要 `using namespace Gdiplus`，改用 `namespace GDIP = Gdiplus` 加 `GDIP::` 前缀。
- 全局钩子 `WH_MOUSE_LL` 跑在独立线程消息循环，回调要快速返回。
- **Lua 依赖**：Lua 源码必须 `g++ -x c++` 编译（非 gcc）；必须定义 `SOL_USE_CXX_LUA=1`（在 `fx_lua_engine.h`）；涉及 sol2 的编译**不要 `-O2`**（MinGW g++ 8.1 会崩），`build.sh` 用 `-O1`；必须静态链接（`-static -static-libgcc -static-libstdc++`）。

以上坑大多已由 `test_contract`（源码结构断言）自动守住，改动前先确认测试仍覆盖。

## 两个习惯

- 提交被文件大小钩子（20KB）拒绝时，照报错把超标的文件按功能拆小再提交。
- 写新函数、新规则前，先搜项目里有没有现成的，别重复造。
- **更新引擎（C++）后同步更新设置器（C#）**：引擎加新命令图元/配置字段，设置器 `FxGenerator.cs`/`ConfigIo.cs`/`MainForm*` 也要跟上，否则设置器找不到选项或全量重写 config 时丢字段。改完两边都跑单测。

## 规则与拦截方式

| 规则 | 由什么拦住 |
|---|---|
| 交差前跑通测试 | 六个测试 exe 退出码非 0 即失败 |
| 窗口 ShowWindow 显示 | `test_contract` 断言 `SW_SHOWNA` + `verify` 查 `IsWindowVisible` |
| 不用 SetLayeredWindowAttributes | `test_contract` 断言源码无此调用 |
| 托盘不用 TPM_RETURNCMD | `test_contract` 断言源码无此标志 |
| 自启注册表键名固定 | `test_contract` 断言键名 + 写删 API |
| 提交文件不过大 | `.git/hooks/pre-commit`（超 20KB 拒绝） |

## 文档路标

- `docs/PROJECT_HANDOVER.md` — 交接总览、架构与历史决策
- `docs/decisions-custom-effects.md` — 设计决策与踩坑索引
- `docs/MANUAL_VERIFY_CHECKLIST.md` — 哪些已自动化守住、哪些需人工验证
