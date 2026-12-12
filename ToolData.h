#pragma once
#include <string>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>

namespace App3Data
{
    enum class ToolKind
    {
        WebApi,        // 通过 WebView2 内的 EN10 API 打开
        CustomPage,    // 应用自带的独立 HTML 工具页
        External,      // 外链（独立 WebView2）
        NativeBoard,   // WinUI 原生白板
        NativeSettings,// 设置页
        Plugin,        // 用户插件（本地 HTML 或外链）
        Empty
    };

    struct ToolItem
    {
        std::wstring id;
        std::wstring name;
        std::wstring group;
        ToolKind kind = ToolKind::Empty;
        std::wstring action;       // JS 调用 / 相对页面 / URL
        std::wstring pluginDir;    // 插件 id（用于启用状态与删除）
        std::wstring description;
        bool enabled = true;
        bool fromPlugin = false;
    };

    struct ToolGroup
    {
        std::wstring name;
        std::vector<ToolItem> tools;
        bool isPluginGroup = false;
    };

    struct Catalog
    {
        std::vector<ToolGroup> groups;
        std::vector<std::wstring> errors;
    };

    std::wstring ToWide(winrt::hstring const& value);
    winrt::hstring ToHstring(std::wstring_view value);
    std::vector<std::wstring> Split(std::wstring_view value, wchar_t sep);
    std::wstring Join(std::vector<std::wstring> const& parts, wchar_t sep);
    std::wstring Trim(std::wstring_view value);
    bool ValidId(std::wstring_view id);

    // 内置分组名（固定顺序）
    std::vector<std::wstring> BuiltinGroupNames();

    // 扫描插件目录并生成完整目录（内置 + 插件），结果写入 *result
    // 必须异步：UI 线程上阻塞等待异步操作会触发 C++/WinRT 断言且有死锁风险
    winrt::Windows::Foundation::IAsyncAction LoadCatalogAsync(Catalog* result);

    // 应用本地设置读写（存放在数据目录下的 settings.ini，UTF-8，每行 key=value）
    std::wstring GetSetting(std::wstring_view key, std::wstring_view fallback = L"");
    void SetSetting(std::wstring_view key, std::wstring_view value);
    std::vector<std::wstring> GetListSetting(std::wstring_view key);
    void SetListSetting(std::wstring_view key, std::vector<std::wstring> const& values);
    bool ContainsString(std::vector<std::wstring> const& values, std::wstring_view value);
    void ClearAllSettings();

    // 数据目录：exe 同级 Data 文件夹（免安装绿色版不依赖包身份）
    std::wstring DataFolderPath();
    // 数据目录的 StorageFolder；首次调用会创建目录
    winrt::Windows::Foundation::IAsyncOperation<winrt::Windows::Storage::StorageFolder> DataFolderAsync();

    // 复制用户选择的插件文件夹到 Plugins\<id>；返回是否成功（失败原因：清单无效/同名目录已存在）
    winrt::Windows::Foundation::IAsyncOperation<bool> InstallPlugin(winrt::Windows::Storage::StorageFolder source);
    // 永久删除 Plugins\<pluginId>；返回是否成功
    winrt::Windows::Foundation::IAsyncOperation<bool> RemovePlugin(std::wstring_view pluginId);
    void SetPluginEnabled(std::wstring_view pluginId, bool enabled);
    bool IsPluginEnabled(std::wstring_view pluginId);

    // 弹出文件夹选择对话框，返回所选路径；取消时返回空串
    std::wstring PickFolderDialog();
}
