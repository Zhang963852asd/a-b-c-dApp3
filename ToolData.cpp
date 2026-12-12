#include "pch.h"
#include "ToolData.h"
#include <algorithm>
#include <sstream>
#include <fstream>
#include <map>
#include <shobjidl_core.h>

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Foundation::Collections;
using namespace winrt::Windows::Storage;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Microsoft::UI::Xaml;

namespace App3Data
{
    // ---------- UTF-8 / UTF-16 互转（设置文件用） ----------
    static std::string WideToUtf8(std::wstring_view value)
    {
        if (value.empty()) return {};
        int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        std::string result(size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
        return result;
    }

    static std::wstring Utf8ToWide(std::string_view value)
    {
        if (value.empty()) return {};
        int size = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
        std::wstring result(size, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size);
        return result;
    }

    // 用 Win32 API 建目录（同步即可，避免在 UI 线程上阻塞等待 WinRT 异步操作）
    static void EnsureDataFolderExists()
    {
        auto path = DataFolderPath();
        CreateDirectoryW(path.c_str(), nullptr);
    }

    std::wstring ToWide(hstring const& value)
    {
        return std::wstring(value.c_str(), value.size());
    }

    hstring ToHstring(std::wstring_view value)
    {
        return hstring(std::wstring(value));
    }

    std::vector<std::wstring> Split(std::wstring_view value, wchar_t sep)
    {
        std::vector<std::wstring> result;
        size_t start = 0;
        while (start <= value.size())
        {
            auto pos = value.find(sep, start);
            if (pos == std::wstring_view::npos)
            {
                result.emplace_back(value.substr(start));
                break;
            }
            result.emplace_back(value.substr(start, pos - start));
            start = pos + 1;
        }
        return result;
    }

    std::wstring Join(std::vector<std::wstring> const& parts, wchar_t sep)
    {
        std::wstring result;
        for (size_t i = 0; i < parts.size(); ++i)
        {
            if (i) result.push_back(sep);
            result += parts[i];
        }
        return result;
    }

    std::wstring Trim(std::wstring_view value)
    {
        size_t b = value.find_first_not_of(L" \t\r\n");
        if (b == std::wstring_view::npos) return L"";
        size_t e = value.find_last_not_of(L" \t\r\n");
        return std::wstring(value.substr(b, e - b + 1));
    }

    bool ValidId(std::wstring_view id)
    {
        if (id.empty() || id.size() > 64) return false;
        for (wchar_t ch : id)
        {
            bool ok = (ch >= L'a' && ch <= L'z') || (ch >= L'0' && ch <= L'9') || ch == L'-' || ch == L'_';
            if (!ok) return false;
        }
        return true;
    }

    std::vector<std::wstring> BuiltinGroupNames()
    {
        return { L"语文", L"数学", L"英语", L"物理", L"化学", L"历史", L"政治", L"生物", L"地理", L"小工具", L"设置" };
    }

    static ToolItem MakeItem(std::wstring id, std::wstring name, std::wstring group, ToolKind kind, std::wstring action)
    {
        ToolItem item;
        item.id = std::move(id);
        item.name = std::move(name);
        item.group = std::move(group);
        item.kind = kind;
        item.action = std::move(action);
        return item;
    }

    static void AddBuiltins(Catalog& catalog)
    {
        auto names = BuiltinGroupNames();
        for (auto const& name : names) catalog.groups.push_back({ name, {}, false });

        auto add = [&](std::wstring_view group, ToolItem item)
        {
            for (auto& g : catalog.groups)
                if (g.name == group) { g.tools.push_back(std::move(item)); break; }
        };

        add(L"语文", MakeItem(L"hanzi", L"汉字", L"语文", ToolKind::WebApi, L"EN10Subjects.hanzi();"));
        add(L"语文", MakeItem(L"pinyin", L"拼音", L"语文", ToolKind::WebApi, L"EN10Subjects.pinyin();"));
        add(L"语文", MakeItem(L"poem", L"古诗词", L"语文", ToolKind::WebApi, L"EN10Subjects.poem();"));
        add(L"语文", MakeItem(L"dictation", L"听写", L"语文", ToolKind::WebApi, L"EN10Subjects.dictation();"));

        add(L"数学", MakeItem(L"geometry", L"几何画板", L"数学", ToolKind::WebApi, L"EN10Subjects.geometry();"));
        add(L"数学", MakeItem(L"func", L"函数工具", L"数学", ToolKind::WebApi, L"EN10Subjects.func();"));
        add(L"数学", MakeItem(L"formula", L"公式编辑", L"数学", ToolKind::WebApi, L"EN10Subjects.formula();"));

        add(L"英语", MakeItem(L"rule", L"四线三格", L"英语", ToolKind::WebApi, L"EN10Subjects.rule();"));
        add(L"英语", MakeItem(L"ipa", L"音标", L"英语", ToolKind::WebApi, L"EN10Subjects.ipa();"));
        add(L"英语", MakeItem(L"dict", L"英汉字典", L"英语", ToolKind::WebApi, L"EN10Subjects.dict();"));

        add(L"物理", MakeItem(L"physicslab", L"物理实验", L"物理", ToolKind::External, L"https://wl.nobook.com/physics/new?moduleId=1"));

        add(L"化学", MakeItem(L"chem", L"化学方程式", L"化学", ToolKind::WebApi, L"EN10Subjects.chem();"));
        add(L"化学", MakeItem(L"chemlab", L"化学实验", L"化学", ToolKind::External, L"https://hx.nobook.com/chemical/new?moduleId=9"));

        add(L"地理", MakeItem(L"planet", L"3D 星球", L"地理", ToolKind::WebApi, L"EN10Subjects.planet();"));

        add(L"小工具", MakeItem(L"board", L"白板", L"小工具", ToolKind::NativeBoard, L""));
        add(L"小工具", MakeItem(L"timer", L"计时器", L"小工具", ToolKind::WebApi, L"EN10Timer.open();"));
        add(L"小工具", MakeItem(L"picker", L"随机点名", L"小工具", ToolKind::WebApi, L"EN10Picker.open();"));
        add(L"小工具", MakeItem(L"bib", L"板中板", L"小工具", ToolKind::WebApi, L"EN10Board.open();"));
        add(L"小工具", MakeItem(L"camera", L"视频展台", L"小工具", ToolKind::WebApi, L"document.getElementById('btn-camera').click();"));
        add(L"小工具", MakeItem(L"mindmap", L"思维导图", L"小工具", ToolKind::WebApi, L"EN10Subjects.mindmap();"));
        add(L"小工具", MakeItem(L"web", L"网页扩展", L"小工具", ToolKind::WebApi, L"EN10.openWeb();"));
        add(L"小工具", MakeItem(L"shape", L"形状", L"小工具", ToolKind::CustomPage, L"app3/shape.html"));
        add(L"小工具", MakeItem(L"piano", L"钢琴", L"小工具", ToolKind::WebApi, L"EN10Piano.open();"));
        add(L"小工具", MakeItem(L"image", L"插入图片", L"小工具", ToolKind::CustomPage, L"app3/image.html"));

        add(L"设置", MakeItem(L"set-appearance", L"外观", L"设置", ToolKind::NativeSettings, L"appearance"));
        add(L"设置", MakeItem(L"set-groups", L"默认展开分组", L"设置", ToolKind::NativeSettings, L"groups"));
        add(L"设置", MakeItem(L"set-startup", L"启动页", L"设置", ToolKind::NativeSettings, L"startup"));
        add(L"设置", MakeItem(L"set-data", L"数据目录", L"设置", ToolKind::NativeSettings, L"data"));
        add(L"设置", MakeItem(L"set-plugins", L"插件管理", L"设置", ToolKind::NativeSettings, L"plugins"));
        add(L"设置", MakeItem(L"set-about", L"关于与重置", L"设置", ToolKind::NativeSettings, L"about"));
    }

    static bool TryGetString(JsonObject const& obj, std::wstring_view key, std::wstring& out)
    {
        auto k = ToHstring(key);
        if (!obj.HasKey(k)) return false;
        auto value = obj.Lookup(k);
        if (value.ValueType() != JsonValueType::String) return false;
        out = ToWide(value.GetString());
        return true;
    }

    // 扫描插件目录。必须用 co_await：在 UI 线程上用 .get() 阻塞等待会触发
    // C++/WinRT 的 check_sta_blocking_wait 断言（fi_sta_thread），且有死锁风险。
    static bool IsHttpUrl(std::wstring const& url)
    {
        return url.rfind(L"http://", 0) == 0 || url.rfind(L"https://", 0) == 0;
    }

    static bool IsSafeEntry(std::wstring const& entry)
    {
        if (entry.empty()) return false;
        if (entry.front() == L'/' || entry.front() == L'\\') return false;
        if (entry.find(L"..") != std::wstring::npos) return false;
        if (entry.find(L':') != std::wstring::npos) return false;
        return true;
    }

    static winrt::Windows::Foundation::IAsyncAction CopyPluginFolderAsync(
        StorageFolder const& source, StorageFolder const& dest, int depth)
    {
        if (depth > 8) throw std::runtime_error("plugin folder too deep");
        auto items = co_await source.GetItemsAsync();
        for (auto const& item : items)
        {
            if (auto folder = item.try_as<StorageFolder>())
            {
                auto sub = co_await dest.CreateFolderAsync(folder.Name(), CreationCollisionOption::OpenIfExists);
                co_await CopyPluginFolderAsync(folder, sub, depth + 1);
            }
            else if (auto file = item.try_as<StorageFile>())
            {
                co_await file.CopyAsync(dest, file.Name(), NameCollisionOption::ReplaceExisting);
            }
        }
    }

    static winrt::Windows::Foundation::IAsyncAction AddPluginsAsync(Catalog* catalogPtr)
    {
        auto& catalog = *catalogPtr;
        try
        {
            auto pluginsRoot = co_await (co_await DataFolderAsync()).CreateFolderAsync(L"Plugins", CreationCollisionOption::OpenIfExists);
            auto folders = co_await pluginsRoot.GetFoldersAsync();

            for (auto const& folder : folders)
            {
                try
                {
                    auto file = co_await folder.GetFileAsync(L"plugin.json");
                    auto text = co_await FileIO::ReadTextAsync(file);
                    auto json = JsonObject::Parse(text);

                    ToolItem item;
                    if (!TryGetString(json, L"id", item.id) || !ValidId(item.id))
                        throw std::runtime_error("invalid id");
                    if (!TryGetString(json, L"name", item.name) || Trim(item.name).empty())
                        throw std::runtime_error("invalid name");
                    if (!TryGetString(json, L"group", item.group) || Trim(item.group).empty())
                        throw std::runtime_error("invalid group");
                    item.group = Trim(item.group);
                    item.name = Trim(item.name);

                    std::wstring entry, url;
                    TryGetString(json, L"entry", entry);
                    TryGetString(json, L"url", url);
                    TryGetString(json, L"description", item.description);
                    entry = Trim(entry);
                    url = Trim(url);
                    if (entry.empty() == url.empty()) throw std::runtime_error("entry/url required exclusively");
                    if (!url.empty() && !IsHttpUrl(url)) throw std::runtime_error("unsupported url scheme");
                    if (!entry.empty() && !IsSafeEntry(entry)) throw std::runtime_error("unsafe entry path");

                    item.pluginDir = folder.Name();
                    item.fromPlugin = true;
                    // 启用状态和删除都以插件目录名为键，必须与设置页 ToggleSwitch 保持一致
                    item.enabled = IsPluginEnabled(folder.Name());
                    if (!url.empty())
                    {
                        item.kind = ToolKind::External;
                        item.action = url;
                    }
                    else
                    {
                        item.kind = ToolKind::Plugin;
                        item.action = folder.Path() + L"\\" + entry;
                    }
                    item.id = L"plugin:" + item.id;

                    ToolGroup* target = nullptr;
                    for (auto& g : catalog.groups)
                        if (g.name == item.group) { target = &g; break; }
                    if (!target)
                    {
                        catalog.groups.push_back({ item.group, {}, true });
                        target = &catalog.groups.back();
                    }
                    target->tools.push_back(std::move(item));
                }
                catch (...)
                {
                    catalog.errors.push_back(ToWide(folder.Name()) + L"：plugin.json 无效或缺少必填字段，已跳过");
                }
            }
        }
        catch (...)
        {
            catalog.errors.push_back(L"插件目录扫描失败");
        }
    }

    winrt::Windows::Foundation::IAsyncAction LoadCatalogAsync(Catalog* result)
    {
        AddBuiltins(*result);
        co_await AddPluginsAsync(result);
    }

    // ---------- 设置：文件版（不依赖包身份） ----------
    static std::wstring SettingsFilePath()
    {
        return DataFolderPath() + L"\\settings.ini";
    }

    static std::map<std::wstring, std::wstring> LoadSettings()
    {
        std::map<std::wstring, std::wstring> result;
        std::ifstream in(SettingsFilePath(), std::ios::binary);
        if (!in) return result;
        std::string line;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            auto pos = line.find('=');
            if (pos == std::string::npos) continue;
            result[Utf8ToWide(line.substr(0, pos))] = Utf8ToWide(line.substr(pos + 1));
        }
        return result;
    }

    static void SaveSettings(std::map<std::wstring, std::wstring> const& values)
    {
        EnsureDataFolderExists();
        std::ofstream out(SettingsFilePath(), std::ios::binary | std::ios::trunc);
        if (!out) return;
        out << "# App3 设置文件\n";
        for (auto const& [key, value] : values)
            out << WideToUtf8(key) << "=" << WideToUtf8(value) << "\n";
    }

    std::wstring GetSetting(std::wstring_view key, std::wstring_view fallback)
    {
        try
        {
            auto values = LoadSettings();
            auto it = values.find(std::wstring(key));
            if (it != values.end()) return it->second;
        }
        catch (...) {}
        return std::wstring(fallback);
    }

    void SetSetting(std::wstring_view key, std::wstring_view value)
    {
        try
        {
            auto values = LoadSettings();
            values[std::wstring(key)] = std::wstring(value);
            SaveSettings(values);
        }
        catch (...) {}
    }

    void ClearAllSettings()
    {
        try { SaveSettings({}); } catch (...) {}
    }

    std::vector<std::wstring> GetListSetting(std::wstring_view key)
    {
        auto value = GetSetting(key);
        if (value.empty()) return {};
        return Split(value, L'|');
    }

    void SetListSetting(std::wstring_view key, std::vector<std::wstring> const& values)
    {
        SetSetting(key, Join(values, L'|'));
    }

    bool ContainsString(std::vector<std::wstring> const& values, std::wstring_view value)
    {
        return std::find_if(values.begin(), values.end(), [&](auto const& item) { return item == value; }) != values.end();
    }

    // ---------- 数据目录：exe 同级 Data ----------
    std::wstring DataFolderPath()
    {
        static std::wstring cached;
        if (!cached.empty()) return cached;

        wchar_t path[4096]{};
        auto length = GetModuleFileNameW(nullptr, path, 4096);
        std::wstring exe(path, length);
        auto pos = exe.find_last_of(L"\\/");
        cached = (pos == std::wstring::npos ? exe : exe.substr(0, pos)) + L"\\Data";
        return cached;
    }

    winrt::Windows::Foundation::IAsyncOperation<StorageFolder> DataFolderAsync()
    {
        EnsureDataFolderExists();
        co_return co_await StorageFolder::GetFolderFromPathAsync(ToHstring(DataFolderPath()));
    }

    bool IsPluginEnabled(std::wstring_view pluginId)
    {
        auto disabled = GetListSetting(L"DisabledPlugins");
        return !ContainsString(disabled, pluginId);
    }

    void SetPluginEnabled(std::wstring_view pluginId, bool enabled)
    {
        auto disabled = GetListSetting(L"DisabledPlugins");
        auto it = std::find(disabled.begin(), disabled.end(), std::wstring(pluginId));
        if (enabled && it != disabled.end()) disabled.erase(it);
        if (!enabled && it == disabled.end()) disabled.emplace_back(pluginId);
        SetListSetting(L"DisabledPlugins", disabled);
    }

    winrt::Windows::Foundation::IAsyncOperation<bool> RemovePlugin(std::wstring_view pluginId)
    {
        try
        {
            auto dataFolder = co_await DataFolderAsync();
            auto root = co_await dataFolder.GetFolderAsync(L"Plugins");
            auto folder = co_await root.GetFolderAsync(ToHstring(pluginId));
            co_await folder.DeleteAsync(StorageDeleteOption::PermanentDelete);
            co_return true;
        }
        catch (...)
        {
            co_return false;
        }
    }

    winrt::Windows::Foundation::IAsyncOperation<bool> InstallPlugin(StorageFolder source)
    {
        StorageFolder dest{ nullptr };
        bool ok = false;
        try
        {
            // 先校验清单，避免复制到一半才发现插件无效
            auto manifest = co_await source.GetFileAsync(L"plugin.json");
            auto text = co_await FileIO::ReadTextAsync(manifest);
            auto json = JsonObject::Parse(text);

            std::wstring id, name, group, entry, url;
            if (!TryGetString(json, L"id", id) || !ValidId(id)) co_return false;
            if (!TryGetString(json, L"name", name) || Trim(name).empty()) co_return false;
            if (!TryGetString(json, L"group", group) || Trim(group).empty()) co_return false;
            TryGetString(json, L"entry", entry);
            TryGetString(json, L"url", url);
            entry = Trim(entry);
            url = Trim(url);
            if (entry.empty() == url.empty()) co_return false;
            if (!url.empty() && !IsHttpUrl(url)) co_return false;
            if (!entry.empty() && !IsSafeEntry(entry)) co_return false;

            auto root = co_await (co_await DataFolderAsync()).CreateFolderAsync(L"Plugins", CreationCollisionOption::OpenIfExists);
            // 用清单 id 作目录名，保证与启用状态、删除操作使用同一个键
            dest = co_await root.CreateFolderAsync(ToHstring(id), CreationCollisionOption::FailIfExists);
            co_await CopyPluginFolderAsync(source, dest, 0);
            ok = true;
        }
        catch (...)
        {
            ok = false;
        }
        if (!ok && dest)
        {
            // 复制中途失败时清掉半成品目录，避免下次同名安装永远失败
            try { co_await dest.DeleteAsync(StorageDeleteOption::PermanentDelete); } catch (...) {}
        }
        co_return ok;
    }

    std::wstring PickFolderDialog()
    {
        // 不用 Microsoft::WRL::ComPtr：wrl/client.h 内部使用未限定的 IInspectable/IUnknown，
        // 与本文件的 using namespace winrt 冲突（C2872），改用原生 COM 指针手动释放。
        std::wstring result;
        IFileDialog* dialog = nullptr;
        if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dialog))) || !dialog)
            return result;

        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        dialog->SetTitle(L"选择插件文件夹（包含 plugin.json）");

        if (SUCCEEDED(dialog->Show(nullptr)))
        {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)) && item)
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    result = path;
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dialog->Release();
        return result;
    }
}
