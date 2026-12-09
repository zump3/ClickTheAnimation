// 特效包系统：包格式、manifest 解析、目录扫描。
// 纯逻辑、无 Win32/GDI+/Lua 依赖，可独立单测。
//
// 一个特效包 = 一个目录，包含：
//   - manifest.json : 元信息（name/author/version/description）
//   - effect.lua    : 特效脚本
//   - assets/       : 可选资源（预留）
#ifndef FX_PACKAGE_H
#define FX_PACKAGE_H

#include <string>
#include <vector>

// 一个特效包
struct EffectPackage {
    std::string id;          // 目录名（唯一标识）
    std::string name;        // 显示名称（manifest 里，缺省用 id）
    std::string author;
    std::string version;
    std::string description;
    std::string luaPath;     // effect.lua 的完整路径（由扫描器填充）

    bool valid() const { return !id.empty() && !luaPath.empty(); }
};

// ---------------------------------------------------------------------------
// manifest 解析：只支持极简 JSON 子集（顶层字符串键值）。
// 例：{ "name": "涟漪", "author": "me", "version": "1.0", "description": "..." }
// 只解析双引号字符串值，忽略其他类型；容错：缺字段/坏 JSON 不报错，返回已解析的部分。
// ---------------------------------------------------------------------------
struct ManifestData {
    std::string name;
    std::string author;
    std::string version;
    std::string description;
};

// 从一段 JSON 文本中提取 "key": "value" 形式的字符串值（极简、容错）。
inline std::string jsonGetString(const std::string& text, const std::string& key) {
    // 查找 "key"
    std::string needle = "\"" + key + "\"";
    size_t k = text.find(needle);
    if (k == std::string::npos) return "";
    // 在 key 之后找 ':'，再找第一个 '"'（值的开始）
    size_t colon = text.find(':', k + needle.size());
    if (colon == std::string::npos) return "";
    size_t valStart = text.find('"', colon + 1);
    if (valStart == std::string::npos) return "";
    size_t valEnd = text.find('"', valStart + 1);
    if (valEnd == std::string::npos) return "";
    return text.substr(valStart + 1, valEnd - valStart - 1);
}

inline ManifestData parseManifest(const std::string& json) {
    ManifestData m;
    m.name        = jsonGetString(json, "name");
    m.author      = jsonGetString(json, "author");
    m.version     = jsonGetString(json, "version");
    m.description = jsonGetString(json, "description");
    return m;
}

// ---------------------------------------------------------------------------
// 目录扫描：给定特效根目录（含结尾分隔符）和一组子目录名（id），
// 为每个存在 manifest.json 和 effect.lua 的子目录构造 EffectPackage。
// 这里用「传入 id 列表 + 读取结果」的纯逻辑形式，方便单测；
// 实际目录遍历在 main.cpp 用 FindFirstFile/FindNextFile 完成。
// ---------------------------------------------------------------------------
inline EffectPackage makePackage(const std::string& id, const std::string& manifestJson,
                                 const std::string& luaPath, bool hasLua) {
    EffectPackage p;
    p.id = id;
    ManifestData m = parseManifest(manifestJson);
    p.name = m.name.empty() ? id : m.name;
    p.author = m.author;
    p.version = m.version;
    p.description = m.description;
    p.luaPath = hasLua ? luaPath : "";
    return p;
}

// ---------------------------------------------------------------------------
// 热加载：文件指纹（修改时间 + 大小），用于检测脚本是否被改动。
// 纯逻辑，不含 Win32/文件系统依赖，便于单测。
// ---------------------------------------------------------------------------
struct FileStamp {
    long long mtime = 0;   // 修改时间（秒或毫秒，任意单调单位，由调用方填充）
    long long size  = 0;   // 文件字节数
    bool      valid = false;   // false = 无有效指纹（如文件不存在/读不到）

    bool operator==(const FileStamp& o) const {
        return mtime == o.mtime && size == o.size && valid == o.valid;
    }
    bool operator!=(const FileStamp& o) const { return !(*this == o); }
};

// 判断是否应重载：新指纹与旧指纹不同（且两者都有效）即视为文件被改动。
// 首次遇到有效指纹（旧指纹无效）也返回 true，表示「从未记录过 → 需要记录/加载」。
// 旧指纹有效、新指纹无效（文件被删）→ 返回 true，让调用方感知脚本消失。
inline bool shouldReload(const FileStamp& oldStamp, const FileStamp& newStamp) {
    if (!oldStamp.valid) return true;    // 首次记录，返回 true 让调用方更新基线
    return oldStamp != newStamp;
}

#endif
