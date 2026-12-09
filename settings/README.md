# 特效设置器（EffectEditor）

可视化创建/编辑鼠标点击特效包的工具，与引擎分离、按需打开。通过界面勾选命令、调参数、实时预览，自动生成 `manifest.json` + `effect.lua` 写入引擎的 `effects/` 目录，引擎约 0.5 秒内热加载生效，无需重启。

## 为什么是 C# WinForms

编辑类 GUI 用 C++ 手写成本高、开发慢，所以设置器独立进程、自由选型，用 C# WinForms 快速实现。引擎本身仍是纯 C++（轻量常驻），不受影响。

## 前置依赖

- **.NET 8 SDK**（本机当前只有 runtime，**必须先装 SDK** 才能编译）
  - 下载：https://dotnet.microsoft.com/download
  - 装完验证：`dotnet --version` 能输出 `8.x` 即可

## 编译与运行

```bash
cd settings
bash build.sh          # 先跑生成器单测，再编译设置器
```

产物：`EffectEditor/bin/Release/net8.0-windows/EffectEditor.exe`

双击运行（或 `dotnet EffectEditor.dll`）。首次打开会引导选择引擎的 `effects/` 目录（也可直接把 exe 放到引擎 exe 同级，它会自动向上找 `effects/`）。

## 使用流程

1. 填「特效包信息」：目录名(id)、显示名、作者、版本、描述。
2. 在「命令列表」用 `+ 脉冲 / + 粒子 / + 拖尾 / + 光晕` 添加命令。
3. 选中某条命令，右侧「参数」面板调数值、点「选择颜色」改颜色。
4. 「预览」画布里点一下，看当前特效效果。
5. 点「生成并保存」→ 写入 `effects/<id>/manifest.json` 和 `effect.lua`。

## 引擎设置（Tab 页）

设置器现在承担引擎的全部设置（引擎托盘菜单已精简为只剩「退出」）：

1. 切到「引擎设置」标签页。
2. 可调：特效类型、颜色、大小、速度、粒子数量、透明度、特效包（下拉选已安装包）、开机自启、启用特效开关。
3. 点「加载当前配置」从引擎 config.ini 读入；点「保存到引擎」写回。
4. 保存后引擎约 0.5 秒内自动轮询检测并生效，**无需重启**。

引擎 config.ini 字段：`effect / color / size / speed / particle / opacity / autostart / enabled / package`（与设置器 ConfigIo 严格对齐）。

## 导入特效包

- 点「导入特效包」，选一个 `.fxp` 文件（本质是 zip）。
- `.fxp` 内部结构：一个以包 id 命名的顶层目录，含 `manifest.json` + `effect.lua`（可选 `assets/`）。
- 导入会解压到引擎 `effects/<id>/`，引擎约 0.5 秒内热加载生效。
- 安全：拒绝 zip 内的路径穿越（`..`、绝对路径、盘符）、非法包 id、缺必需文件；目标包已存在时先确认再覆盖。

## 导出特效包

- 点「导出特效包」，从引擎 `effects/` 下选一个已有特效包（含 `manifest.json` + `effect.lua`），打包成 `.fxp`。
- 导出会把包目录（含可选 `assets/` 子目录）整体打包，zip 内统一为「顶层目录（包 id）/ 文件」结构，与导入完全对称（可导出→再导入往返）。
- 与导入互为逆操作，方便把你做的特效分享给别人。

## 命令原语对照

| 界面命令 | 生成函数 | 关键参数 |
|---|---|---|
| 脉冲 | `emit_pulse(x,y,r0,r1,dur,r,g,b,a)` | 起始半径/结束半径/时长 |
| 粒子 | `emit_particle(x,y,angle,speed,gravity,size,r,g,b,a)` | 角度/速度/重力/尺寸 |
| 拖尾 | `emit_trail(x,y,len,dur,r,g,b,a)` | 拖尾长度/时长 |
| 光晕 | `emit_glow(x,y,size,dur,r,g,b,a)` | 尺寸/时长 |

## 测试

生成器核心逻辑（`FxGenerator.cs`）不依赖 WinForms，可单测：

```bash
cd settings
bash build.sh test    # 只跑单测
```

覆盖：四类命令的 Lua 生成、数值格式化、on_click 包装、manifest 中文与引号转义、目录名 id 校验（含路径穿越拦截），导入器的路径安全/顶层目录提取/正常导入/重复导入/缺文件/路径穿越，以及导出器的正常导出/含子目录/NotFound/MissingLua/round-trip 往返。

## 与引擎的边界

- 设置器只负责「写文件」，引擎只负责「读文件 + 渲染」，通过 `effects/<id>/` 目录松耦合。
- 设置器崩溃/关闭不影响引擎；引擎不依赖设置器存在。
- 目录名 id 已做白名单校验（字母数字/中划线/下划线），防止路径穿越。
