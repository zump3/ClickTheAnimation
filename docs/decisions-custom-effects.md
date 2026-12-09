# 设计决策：脚本式自定义特效 + 引擎/设置器分离

> 记录日期：2026-12-07（后续仅维护「已定决策」与「踩坑索引」，进展细节见 Git 历史与 `PROJECT_HANDOVER.md`）

## 已定决策

| 决策 | 结论 |
|---|---|
| 脚本语言 | Lua 5.4.6（门槛低、解释器小、适合分发） |
| Lua 绑定 | sol2 v3.3.0（纯头文件） |
| 进程架构 | 特效引擎（C++ 常驻）+ 设置器（C# WinForms 按需打开），两进程松耦合 |
| 通信方式 | 设置器写文件（`config.ini` + `effects/<id>/`）→ 引擎 0.5s 轮询热加载 |
| 脚本特效 | `effects/<id>/effect.lua` 定义 `on_click(x,y)`，通过命令原语输出绘图命令 |
| 命令原语 | `Pulse`/`Particle`/`Trail`/`Glow`/`Petal` 五种（`fx_cmds.h`） |
| 特效包格式 | 一个包 = 一个目录，含 `manifest.json` + `effect.lua` + 可选 `assets/`；导入导出走 `.fxp`（zip） |
| 设置器技术栈 | C# WinForms（`net8.0-windows`），生成/导入/导出/配置读写均为纯逻辑可单测 |

## 踩坑索引

完整坑与拦截方式以 `AGENTS.md` 为唯一出处（避免多处重复）。最高危几条：

| 坑 | 拦截方式 |
|---|---|
| Lua 必须 `g++ -x c++` 编译 + `SOL_USE_CXX_LUA=1` + `-O1` + 静态链接 | `build.sh` 参数 |
| 特效窗口创建后必须 `ShowWindow(SW_SHOWNA)` | `verify.exe` + `test_contract.exe` |
| 托盘菜单不能加 `TPM_RETURNCMD`、只保留「退出」 | `test_contract.exe` |
| 分层窗口只用 `UpdateLayeredWindow`，别用 `SetLayeredWindowAttributes` | `test_contract.exe` |
| 不 `using namespace Gdiplus`（与 `Effect`/`Config` 冲突） | `test_contract.exe` |
| `loadConfig` 用窄字符 `fscanf`（`fwscanf %ls` 会段错误） | `verify.exe` |
| `loadLuaEffects` 持锁重入死锁 | `verify.exe` |

## 参考项目（调研结论）

- **MFCMouseEffect**（C++/MIT）：引擎 + WASM 插件，命令原语思想来源。
- **ClickShow**（C#）：纯鼠标点击特效，无脚本自定义。
- **MouseTrailFx**（C++/Win32）：单文件、零依赖、分层窗口，技术栈最接近。

## 当前状态（P1–P5 已完成）

- ✅ P1 Lua 引擎内核 + 接入主程序
- ✅ P2 渲染打磨 + 单测
- ✅ P3 特效包格式 + 多包切换 + 热加载 + 导入导出
- ✅ P4 C# 设置器 + 引擎设置迁移
- ✅ P5 分发（Inno Setup 安装包 `dist/setup.iss`）
