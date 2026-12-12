#include "pch.h"
#include "MainWindow.xaml.h"
#include <winrt/Microsoft.UI.Xaml.Media.Animation.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.UI.h>
#include <algorithm>
#include <sstream>

#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Storage;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Media;
using namespace winrt::Microsoft::UI::Xaml::Media::Animation;
using namespace winrt::Microsoft::Web::WebView2::Core;

using App3Data::ToHstring;
using App3Data::ToWide;

namespace muxc = winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::App3::implementation
{
    namespace
    {
        const wchar_t* ViewNames[] = { L"首页", L"工具", L"外链", L"白板", L"空状态", L"设置" };

        std::wstring Lower(std::wstring value)
        {
            std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
            return value;
        }

        bool Matches(std::wstring_view text, std::wstring_view filter)
        {
            if (filter.empty()) return true;
            return Lower(std::wstring(text)).find(filter) != std::wstring::npos;
        }

        Button MakeNavButton(std::wstring_view text, bool selected)
        {
            Button button;
            button.Content(box_value(ToHstring(text)));
            button.HorizontalAlignment(HorizontalAlignment::Stretch);
            button.Height(34);
            button.Margin(Thickness{ 0, 1, 0, 1 });
            button.Padding(Thickness{ 12, 4, 10, 4 });
            button.Background(selected ? SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 47, 86, 70))
                                       : SolidColorBrush(Windows::UI::ColorHelper::FromArgb(0, 0, 0, 0)));
            button.Foreground(SolidColorBrush(selected ? Windows::UI::Colors::White() : Windows::UI::ColorHelper::FromArgb(255, 183, 192, 203)));
            button.BorderThickness(Thickness{ 0 });
            button.FontSize(13);
            button.HorizontalContentAlignment(HorizontalAlignment::Left);
            return button;
        }

        TextBlock MakeText(std::wstring_view text, double size, Windows::UI::Color color)
        {
            TextBlock block;
            block.Text(ToHstring(text));
            block.FontSize(size);
            block.Foreground(SolidColorBrush(color));
            block.TextWrapping(TextWrapping::Wrap);
            return block;
        }
    }

    MainWindow::MainWindow()
    {
        InitializeComponent();
        RootGrid().Loaded({ this, &MainWindow::OnLoaded });
        BoardWidthSlider().ValueChanged({ this, &MainWindow::BoardWidthSlider_ValueChanged });
        toastTimer_.Interval(winrt::Windows::Foundation::TimeSpan{ 30000000 });
        toastTimer_.Tick([this](IInspectable const&, IInspectable const&)
        {
            Toast().Visibility(Visibility::Collapsed);
            toastTimer_.Stop();
        });
        penColor_ = Windows::UI::Colors::White();
        ApplyTitleBar();
    }

    void MainWindow::ApplyTitleBar()
    {
        try
        {
            ExtendsContentIntoTitleBar(true);
            SetTitleBar(TitleDragArea());
            auto bar = AppWindow().TitleBar();
            bar.ButtonBackgroundColor(Windows::UI::ColorHelper::FromArgb(255, 21, 24, 29));
            bar.ButtonForegroundColor(Windows::UI::Colors::White());
            bar.ButtonHoverBackgroundColor(Windows::UI::ColorHelper::FromArgb(255, 40, 46, 55));
            bar.ButtonHoverForegroundColor(Windows::UI::Colors::White());
        }
        catch (...) {}
    }

    std::wstring MainWindow::ToolsRoot()
    {
        try
        {
            auto packagePath = ToWide(Windows::ApplicationModel::Package::Current().InstalledLocation().Path());
            return packagePath + L"\\Assets\\Tools";
        }
        catch (...)
        {
            wchar_t path[4096]{};
            auto length = GetModuleFileNameW(nullptr, path, 4096);
            std::wstring exe(path, length);
            auto pos = exe.find_last_of(L"\\/");
            return (pos == std::wstring::npos ? exe : exe.substr(0, pos)) + L"\\Assets\\Tools";
        }
    }

    hstring MainWindow::FileUri(std::wstring_view path)
    {
        std::wstring normalized(path);
        std::replace(normalized.begin(), normalized.end(), L'\\', L'/');
        Uri uri(L"file:///" + normalized);
        return uri.AbsoluteUri();
    }

    void MainWindow::OnLoaded(IInspectable const&, RoutedEventArgs const&)
    {
        LoadSettings();
        BuildDefaultGroups();
        RefreshEgg();
        ApplyTitleBar();
        InitializeWebAsync();
        InitializeExternalAsync();
        ShowHome();
        // 目录异步加载（UI 线程上不能用 .get() 阻塞等待），完成后刷新侧栏并按需打开上次工具
        RefreshCatalogAsync();
    }

    winrt::fire_and_forget MainWindow::RefreshCatalogAsync()
    {
        auto ui = apartment_context();
        App3Data::Catalog catalog;
        co_await App3Data::LoadCatalogAsync(&catalog);
        co_await ui;
        catalog_ = std::move(catalog);
        BuildSidebar();
        BuildRecent();
        BuildPluginList();

        if (filter_.empty() && !currentToolId_.empty() &&
            App3Data::GetSetting(L"StartupCombo", L"0") == L"1")
        {
            if (auto tool = FindToolById(currentToolId_)) ShowToolAsync(*tool);
        }
    }

    void MainWindow::LoadSettings()
    {
        filter_ = App3Data::GetSetting(L"SearchFilter");
        // 同步回搜索框，否则重启后侧栏处于过滤状态但输入框看起来是空的
        SearchBox().Text(ToHstring(filter_));
        currentToolId_ = App3Data::GetSetting(L"LastTool");
        sidebarCollapsed_ = App3Data::GetSetting(L"SidebarCollapsed") == L"1";
        ApplySidebarState();
        auto theme = App3Data::GetSetting(L"Theme", L"0");
        ThemeCombo().SelectedIndex(theme == L"1" ? 1 : 0);
        RootGrid().RequestedTheme(theme == L"1" ? ElementTheme::Default : ElementTheme::Dark);
        StartupCombo().SelectedIndex(App3Data::GetSetting(L"StartupCombo", L"0") == L"1" ? 1 : 0);
        MirrorCompensationCheck().IsChecked(App3Data::GetSetting(L"MirrorCompensation", L"0") == L"1");
        DataPathText().Text(App3Data::DataFolderPath());
    }

    void MainWindow::SaveNavigationState()
    {
        App3Data::SetSetting(L"LastTool", currentToolId_);
        App3Data::SetSetting(L"SidebarCollapsed", sidebarCollapsed_ ? L"1" : L"0");
    }

    // 收起时保留 44px 窄条只放切换按钮，否则按钮随侧栏一起消失就无法再展开
    void MainWindow::ApplySidebarState()
    {
        SidebarColumn().Width(GridLength(sidebarCollapsed_ ? 44.0 : 240.0, GridUnitType::Pixel));
        // E76B=左尖括号（收起），E76C=右尖括号（展开），需配合 Segoe Fluent Icons 字体
        CollapseGlyph().Text(sidebarCollapsed_ ? L"\uE76C" : L"\uE76B");
        CollapseLabel().Visibility(sidebarCollapsed_ ? Visibility::Collapsed : Visibility::Visible);
        SidebarScroll().Visibility(sidebarCollapsed_ ? Visibility::Collapsed : Visibility::Visible);
    }

    void MainWindow::BuildSidebar()
    {
        GroupsPanel().Children().Clear();
        auto expanded = App3Data::GetListSetting(L"ExpandedGroups");
        auto normalizedFilter = Lower(filter_);

        for (auto const& group : catalog_.groups)
        {
            std::vector<App3Data::ToolItem> visible;
            for (auto const& tool : group.tools)
                if (tool.enabled && (Matches(tool.name, normalizedFilter) || Matches(group.name, normalizedFilter)))
                    visible.push_back(tool);

            if (!normalizedFilter.empty() && visible.empty()) continue;

            auto isExpanded = normalizedFilter.empty() ? App3Data::ContainsString(expanded, group.name) : true;

            StackPanel container;
            container.Margin(Thickness{ 0, 2, 0, 2 });

            Button header;
            header.HorizontalAlignment(HorizontalAlignment::Stretch);
            header.Height(36);
            header.Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(0, 0, 0, 0)));
            header.Foreground(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 221, 228, 236)));
            header.BorderThickness(Thickness{ 0 });
            header.Padding(Thickness{ 8, 4, 8, 4 });

            StackPanel headerContent;
            headerContent.Orientation(Orientation::Horizontal);
            headerContent.Spacing(8);
            TextBlock arrow;
            arrow.Text(isExpanded ? L"\uE70D" : L"\uE70C");
            arrow.FontFamily(FontFamily(L"Segoe Fluent Icons"));
            arrow.FontSize(12);
            arrow.Foreground(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 139, 149, 162)));
            arrow.VerticalAlignment(VerticalAlignment::Center);
            headerContent.Children().Append(arrow);
            headerContent.Children().Append(MakeText(group.name, 13, Windows::UI::ColorHelper::FromArgb(255, 221, 228, 236)));
            header.Content(headerContent);

            auto groupName = group.name;
            header.Click([this, groupName, expanded](IInspectable const&, RoutedEventArgs const&)
            {
                auto current = App3Data::GetListSetting(L"ExpandedGroups");
                if (App3Data::ContainsString(current, groupName))
                {
                    std::vector<std::wstring> next;
                    for (auto const& item : current) if (item != groupName) next.push_back(item);
                    App3Data::SetListSetting(L"ExpandedGroups", next);
                }
                else
                {
                    current.push_back(groupName);
                    App3Data::SetListSetting(L"ExpandedGroups", current);
                }
                BuildSidebar();
            });
            container.Children().Append(header);

            if (isExpanded)
            {
                StackPanel items;
                items.Margin(Thickness{ 24, 2, 0, 4 });
                for (auto const& tool : visible)
                {
                    auto button = MakeNavButton(tool.name, tool.id == currentToolId_);
                    auto toolCopy = tool;
                    button.Click([this, toolCopy](IInspectable const&, RoutedEventArgs const&)
                    {
                        ShowToolAsync(toolCopy);
                    });
                    items.Children().Append(button);
                }
                if (visible.empty())
                    items.Children().Append(MakeText(L"暂无工具，待添加", 11, Windows::UI::ColorHelper::FromArgb(255, 123, 132, 144)));

                container.Children().Append(items);

                // 展开轻微淡入动画
                Microsoft::UI::Xaml::Media::Animation::DoubleAnimation animation;
                animation.From(box_value(0.0).as<IReference<double>>());
                animation.To(box_value(1.0).as<IReference<double>>());
                animation.Duration(winrt::Microsoft::UI::Xaml::Duration(winrt::Windows::Foundation::TimeSpan{ 1800000 }));
                Storyboard storyboard;
                Storyboard::SetTarget(animation, items);
                Storyboard::SetTargetProperty(animation, L"Opacity");
                storyboard.Children().Append(animation);
                storyboard.Begin();
            }

            GroupsPanel().Children().Append(container);
        }
    }

    void MainWindow::BuildRecent()
    {
        RecentPanel().Children().Clear();
        auto recent = App3Data::GetListSetting(L"RecentTools");
        if (recent.empty())
        {
            RecentPanel().Children().Append(MakeText(L"还没有使用记录。从左侧选一个工具开始吧。", 12, Windows::UI::ColorHelper::FromArgb(255, 139, 149, 162)));
            return;
        }
        for (auto const& id : recent)
        {
            auto tool = FindToolById(id);
            if (!tool) continue;
            auto button = MakeNavButton(tool->name + L"  ·  " + tool->group, false);
            // 限定宽度并靠左，避免按钮过长；MakeNavButton 设的是 Stretch，需显式改回 Left
            button.MaxWidth(360);
            button.HorizontalAlignment(HorizontalAlignment::Left);
            auto copy = *tool;
            button.Click([this, copy](IInspectable const&, RoutedEventArgs const&) { ShowToolAsync(copy); });
            RecentPanel().Children().Append(button);
        }
    }

    void MainWindow::BuildDefaultGroups()
    {
        DefaultGroupsPanel().Children().Clear();
        auto defaults = App3Data::GetListSetting(L"DefaultGroups");
        if (defaults.empty()) defaults = { L"语文", L"数学", L"小工具" };
        for (auto const& name : App3Data::BuiltinGroupNames())
        {
            CheckBox box;
            box.Content(box_value(ToHstring(name)));
            box.IsChecked(App3Data::ContainsString(defaults, name));
            box.Foreground(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 200, 208, 217)));
            auto onToggled = [](IInspectable const& sender, RoutedEventArgs const&)
            {
                auto cb = sender.as<CheckBox>();
                auto list = App3Data::GetListSetting(L"DefaultGroups");
                auto value = ToWide(cb.Content().as<hstring>());
                if (cb.IsChecked().Value())
                {
                    if (!App3Data::ContainsString(list, value)) list.push_back(value);
                }
                else
                {
                    std::vector<std::wstring> next;
                    for (auto const& item : list) if (item != value) next.push_back(item);
                    list = next;
                }
                App3Data::SetListSetting(L"DefaultGroups", list);
            };
            box.Checked(onToggled);
            box.Unchecked(onToggled);
            DefaultGroupsPanel().Children().Append(box);
        }
    }

    void MainWindow::BuildPluginList()
    {
        PluginListPanel().Children().Clear();
        std::wstring errors;
        for (auto const& error : catalog_.errors) errors += error + L"\n";
        PluginErrorsText().Text(errors);

        int count = 0;
        for (auto const& group : catalog_.groups)
            for (auto const& tool : group.tools)
                if (!tool.fromPlugin) continue;
                else
                {
                    ++count;
                    Border card;
                    card.Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 29, 34, 41)));
                    card.BorderBrush(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 45, 52, 62)));
                    card.BorderThickness(Thickness{ 1 });
                    card.CornerRadius(CornerRadius{ 8, 8, 8, 8 });
                    card.Padding(Thickness{ 12, 10, 12, 10 });

                    StackPanel root;
                    root.Spacing(6);
                    root.Children().Append(MakeText(tool.name + L"   [" + tool.group + L"]", 13, Windows::UI::ColorHelper::FromArgb(255, 232, 236, 241)));
                    root.Children().Append(MakeText(L"id: " + tool.pluginDir + L"   ·   来源: " +
                        (tool.kind == App3Data::ToolKind::External ? std::wstring(L"外链") : std::wstring(L"本地")),
                        11, Windows::UI::ColorHelper::FromArgb(255, 139, 149, 162)));

                    StackPanel row;
                    row.Orientation(Orientation::Horizontal);
                    row.Spacing(10);
                    muxc::ToggleSwitch toggle;
                    toggle.IsOn(tool.enabled);
                    toggle.OnContent(box_value(L"启用"));
                    toggle.OffContent(box_value(L"停用"));
                    auto id = tool.pluginDir;
                    toggle.Toggled([this, id](IInspectable const& sender, RoutedEventArgs const&)
                    {
                        auto sw = sender.as<muxc::ToggleSwitch>();
                        App3Data::SetPluginEnabled(id, sw.IsOn());
                        RefreshCatalogAsync();
                        ShowToast(sw.IsOn() ? L"插件已启用" : L"插件已停用");
                    });
                    row.Children().Append(toggle);

                    Button remove;
                    remove.Content(box_value(L"删除"));
                    remove.Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 90, 42, 42)));
                    remove.Foreground(SolidColorBrush(Windows::UI::Colors::White()));
                    remove.Click([this, id](IInspectable const&, RoutedEventArgs const&) { RemovePluginAsync(ToHstring(id)); });
                    row.Children().Append(remove);
                    root.Children().Append(row);

                    card.Child(root);
                    PluginListPanel().Children().Append(card);
                }

        if (count == 0)
            PluginListPanel().Children().Append(MakeText(L"还没有安装插件。点击「安装插件文件夹…」添加一个。", 12,
                Windows::UI::ColorHelper::FromArgb(255, 139, 149, 162)));
    }

    std::vector<App3Data::ToolItem const*> MainWindow::FindTools(std::wstring_view name) const
    {
        std::vector<App3Data::ToolItem const*> result;
        for (auto const& group : catalog_.groups)
            if (group.name == name)
                for (auto const& tool : group.tools)
                    result.push_back(&tool);
        return result;
    }

    App3Data::ToolItem const* MainWindow::FindToolById(std::wstring_view id) const
    {
        for (auto const& group : catalog_.groups)
            for (auto const& tool : group.tools)
                if (tool.id == id) return &tool;
        return nullptr;
    }

    void MainWindow::SelectViews(int view)
    {
        HomeView().Visibility(view == 0 ? Visibility::Visible : Visibility::Collapsed);
        WebToolView().Visibility(view == 1 ? Visibility::Visible : Visibility::Collapsed);
        ExternalView().Visibility(view == 2 ? Visibility::Visible : Visibility::Collapsed);
        BoardView().Visibility(view == 3 ? Visibility::Visible : Visibility::Collapsed);
        EmptyView().Visibility(view == 4 ? Visibility::Visible : Visibility::Collapsed);
        SettingsView().Visibility(view == 5 ? Visibility::Visible : Visibility::Collapsed);
    }

    void MainWindow::ShowHome()
    {
        SelectViews(0);
        TitleText().Text(L"学科工具箱");
        BuildRecent();
        RefreshEgg();
    }

    void MainWindow::ShowEmpty(std::wstring_view groupName)
    {
        SelectViews(4);
        TitleText().Text(ToHstring(groupName));
    }

    void MainWindow::ShowSettingsView(std::wstring_view section)
    {
        SelectViews(5);
        TitleText().Text(L"设置");
        std::wstring label(L"设置");
        if (!section.empty()) label += L" · " + std::wstring(section);
        SettingsSectionText().Text(ToHstring(label));
        DataPathText().Text(App3Data::DataFolderPath());
        BuildPluginList();
        BuildDefaultGroups();
    }

    void MainWindow::ShowToast(std::wstring_view message)
    {
        ToastText().Text(ToHstring(message));
        Toast().Visibility(Visibility::Visible);
        toastTimer_.Start();
    }

    bool MainWindow::IsEggUnlocked() const
    {
        return App3Data::GetSetting(L"Theme", L"0") == L"1" &&
               App3Data::GetSetting(L"StartupCombo", L"0") == L"1" &&
               App3Data::GetSetting(L"SidebarCollapsed", L"0") == L"1" &&
               App3Data::GetSetting(L"MirrorCompensation", L"0") == L"1";
    }

    void MainWindow::RefreshEgg()
    {
        EggText().Visibility(IsEggUnlocked() ? Visibility::Visible : Visibility::Collapsed);
    }

    void MainWindow::MirrorCompensationCheck_Changed(IInspectable const& sender, RoutedEventArgs const&)
    {
        auto check = sender.as<CheckBox>();
        App3Data::SetSetting(L"MirrorCompensation", check.IsChecked().Value() ? L"1" : L"0");
        RefreshEgg();
    }

    winrt::fire_and_forget MainWindow::InitializeWebAsync()
    {
        auto ui = apartment_context();
        if (webInitialized_ || webInitializing_) co_return;
        webInitializing_ = true;
        bool failed = false;
        try
        {
            auto options = CoreWebView2EnvironmentOptions();
            options.AdditionalBrowserArguments(L"--allow-file-access-from-files --autoplay-policy=no-user-gesture-required");
            auto env = co_await CoreWebView2Environment::CreateWithOptionsAsync(L"", App3Data::DataFolderPath() + L"\\WebView2", options);
            // co_await 异步操作后会恢复到线程池线程，访问 UI 控件前必须切回 UI 线程（否则触发 fi_sta_thread 断言）
            co_await ui;
            // EnsureCoreWebView2Async 返回 IAsyncAction（void），CoreWebView2 需从控件属性取
            co_await ToolWebView().EnsureCoreWebView2Async(env);
            co_await ui;
            auto core = ToolWebView().CoreWebView2();
            core.Settings().IsWebMessageEnabled(true);
            core.PermissionRequested([](CoreWebView2 const&, CoreWebView2PermissionRequestedEventArgs const& args)
            {
                auto kind = args.PermissionKind();
                if (kind == CoreWebView2PermissionKind::Camera || kind == CoreWebView2PermissionKind::Microphone)
                    args.State(CoreWebView2PermissionState::Allow);
            });
            core.WebMessageReceived({ this, &MainWindow::OnWebMessage });
            webInitialized_ = true;
        }
        catch (...)
        {
            failed = true;
        }
        co_await ui;
        webInitializing_ = false;
        if (failed)
        {
            // 初始化失败后必须清掉待打开工具，否则每次 ShowToolAsync 都会再次初始化并无限重试
            pendingWebToolId_.clear();
            ShowToast(L"内置工具页初始化失败，请确认已安装 WebView2 运行时");
            co_return;
        }
        if (!pendingWebToolId_.empty())
        {
            auto id = pendingWebToolId_;
            pendingWebToolId_.clear();
            if (auto tool = FindToolById(id)) ShowToolAsync(*tool);
        }
    }

    winrt::fire_and_forget MainWindow::InitializeExternalAsync()
    {
        auto ui = apartment_context();
        if (externalInitialized_ || externalInitializing_) co_return;
        externalInitializing_ = true;
        bool failed = false;
        try
        {
            auto env = co_await CoreWebView2Environment::CreateWithOptionsAsync(L"", App3Data::DataFolderPath() + L"\\WebView2External", CoreWebView2EnvironmentOptions());
            co_await ui;
            co_await ExternalWebView().EnsureCoreWebView2Async(env);
            co_await ui;
            auto core = ExternalWebView().CoreWebView2();
            // 外链是任意远端页面，不开启消息桥、不自动授权摄像头/麦克风
            core.Settings().IsWebMessageEnabled(false);
            core.NavigationCompleted([this](CoreWebView2 const&, CoreWebView2NavigationCompletedEventArgs const& args)
            {
                OfflineHint().Visibility(args.IsSuccess() ? Visibility::Collapsed : Visibility::Visible);
            });
            core.NewWindowRequested([](CoreWebView2 const&, CoreWebView2NewWindowRequestedEventArgs const& args)
            {
                args.Handled(true);
                try
                {
                    auto uri = Uri(args.Uri());
                    auto scheme = ToWide(uri.SchemeName());
                    if (scheme == L"http" || scheme == L"https")
                        Windows::System::Launcher::LaunchUriAsync(uri);
                }
                catch (...) {}
            });
            externalInitialized_ = true;
        }
        catch (...)
        {
            failed = true;
        }
        co_await ui;
        externalInitializing_ = false;
        if (failed)
        {
            pendingExternalToolId_.clear();
            ShowToast(L"外链页面初始化失败，请检查 WebView2 运行时");
            co_return;
        }
        if (!pendingExternalToolId_.empty())
        {
            auto id = pendingExternalToolId_;
            pendingExternalToolId_.clear();
            if (auto tool = FindToolById(id)) ShowToolAsync(*tool);
        }
    }

    void MainWindow::OnWebMessage(CoreWebView2 const&, CoreWebView2WebMessageReceivedEventArgs const& args)
    {
        try
        {
            auto json = JsonObject::Parse(args.TryGetWebMessageAsString());
            auto type = ToWide(json.GetNamedString(L"type"));
            if (type == L"savePng")
                SavePngAsync(json.GetNamedString(L"data"), json.GetNamedString(L"name"));
            else if (type == L"notify")
                ShowToast(ToWide(json.GetNamedString(L"message")));
            else if (type == L"openExternal")
            {
                auto uri = Uri(json.GetNamedString(L"url"));
                auto scheme = ToWide(uri.SchemeName());
                // 只允许 http/https，避免本地页面借原生接口启动任意协议
                if (scheme == L"http" || scheme == L"https")
                    Windows::System::Launcher::LaunchUriAsync(uri);
            }
            else if (type == L"closeTool")
                ShowHome();
        }
        catch (...) {}
    }

    winrt::fire_and_forget MainWindow::SavePngAsync(hstring dataUrl, hstring name)
    {
        auto ui = apartment_context();
        bool failed = false;
        try
        {
            auto text = ToWide(dataUrl);
            auto comma = text.find(L',');
            if (comma != std::wstring::npos) text = text.substr(comma + 1);
            auto buffer = Windows::Security::Cryptography::CryptographicBuffer::DecodeFromBase64String(ToHstring(text));
            auto folder = co_await (co_await App3Data::DataFolderAsync()).CreateFolderAsync(L"Exports", CreationCollisionOption::OpenIfExists);
            auto safeName = ToWide(name);
            std::wstring cleaned;
            for (wchar_t ch : safeName)
                if (ch != L'/' && ch != L'\\' && ch != L':' && ch != L'*' && ch != L'?' && ch != L'"' && ch != L'<' && ch != L'>' && ch != L'|')
                    cleaned.push_back(ch);
            if (cleaned.empty()) cleaned = L"导出图片";
            auto file = co_await folder.CreateFileAsync(ToHstring(cleaned), CreationCollisionOption::GenerateUniqueName);
            co_await FileIO::WriteBufferAsync(file, buffer);
            co_await ui;
            ShowToast(L"已导出 PNG：" + ToWide(file.Name()));
        }
        catch (...)
        {
            // co_await 不能出现在 catch 块内，改为置标志后在块外恢复上下文
            failed = true;
        }
        if (failed)
        {
            co_await ui;
            ShowToast(L"PNG 导出失败");
        }
        co_return;
    }

    winrt::fire_and_forget MainWindow::ShowToolAsync(App3Data::ToolItem item)
    {
        auto ui = apartment_context();
        currentToolId_ = item.id;
        auto recent = App3Data::GetListSetting(L"RecentTools");
        std::vector<std::wstring> next;
        next.push_back(item.id);
        for (auto const& id : recent) if (id != item.id) next.push_back(id);
        if (next.size() > 8) next.resize(8);
        App3Data::SetListSetting(L"RecentTools", next);
        App3Data::SetSetting(L"LastTool", item.id);
        SaveNavigationState();
        TitleText().Text(ToHstring(item.name));

        if (item.kind == App3Data::ToolKind::NativeBoard)
        {
            SelectViews(3);
            BuildSidebar();
            co_return;
        }
        if (item.kind == App3Data::ToolKind::NativeSettings)
        {
            ShowSettingsView(item.action);
            BuildSidebar();
            co_return;
        }
        if (item.kind == App3Data::ToolKind::External)
        {
            SelectViews(2);
            ExternalTitle().Text(ToHstring(item.name));
            if (!externalInitialized_)
            {
                pendingExternalToolId_ = item.id;
                InitializeExternalAsync();
                co_await ui;
                co_return;
            }
            try
            {
                OfflineHint().Visibility(Visibility::Collapsed);
                ExternalWebView().Source(Uri(ToHstring(item.action)));
            }
            catch (...) { OfflineHint().Visibility(Visibility::Visible); }
            BuildSidebar();
            co_return;
        }

        SelectViews(1);
        WebToolTitle().Text(ToHstring(item.name));
        if (!webInitialized_)
        {
            pendingWebToolId_ = item.id;
            InitializeWebAsync();
            co_await ui;
            co_return;
        }

        std::wstring url;
        if (item.kind == App3Data::ToolKind::WebApi)
            url = ToWide(FileUri(ToolsRoot() + L"\\app3\\host.html")) + L"?tool=" + item.id;
        else if (item.kind == App3Data::ToolKind::CustomPage)
            url = ToWide(FileUri(ToolsRoot() + L"\\" + item.action));
        else
            url = ToWide(FileUri(item.action));

        try { ToolWebView().Source(Uri(ToHstring(url))); }
        catch (...) { ShowToast(L"工具页面加载失败"); }
        BuildSidebar();
        co_return;
    }

    void MainWindow::HomeButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        ShowHome();
    }

    void MainWindow::CollapseButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        sidebarCollapsed_ = !sidebarCollapsed_;
        ApplySidebarState();
        SaveNavigationState();
        RefreshEgg();
    }

    void MainWindow::SearchBox_TextChanged(AutoSuggestBox const& sender, AutoSuggestBoxTextChangedEventArgs const&)
    {
        filter_ = ToWide(sender.Text());
        App3Data::SetSetting(L"SearchFilter", filter_);
        BuildSidebar();
    }

    void MainWindow::QuickBoard_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (auto tool = FindToolById(L"board")) ShowToolAsync(*tool);
    }

    void MainWindow::QuickPlugins_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (auto tool = FindToolById(L"set-plugins")) ShowToolAsync(*tool);
    }

    void MainWindow::ThemeCombo_SelectionChanged(IInspectable const& sender, SelectionChangedEventArgs const&)
    {
        auto combo = sender.as<ComboBox>();
        auto value = combo.SelectedIndex() == 1 ? L"1" : L"0";
        App3Data::SetSetting(L"Theme", value);
        RootGrid().RequestedTheme(combo.SelectedIndex() == 1 ? ElementTheme::Default : ElementTheme::Dark);
        RefreshEgg();
    }

    void MainWindow::StartupCombo_SelectionChanged(IInspectable const& sender, SelectionChangedEventArgs const&)
    {
        App3Data::SetSetting(L"StartupCombo", sender.as<ComboBox>().SelectedIndex() == 1 ? L"1" : L"0");
        RefreshEgg();
    }

    winrt::fire_and_forget MainWindow::OpenDataFolder_Click(IInspectable const&, RoutedEventArgs const&)
    {
        try
        {
            auto folder = co_await App3Data::DataFolderAsync();
            Windows::System::Launcher::LaunchFolderAsync(folder);
        }
        catch (...) {}
    }

    winrt::fire_and_forget MainWindow::OpenPluginsFolderAsync()
    {
        auto ui = apartment_context();
        try
        {
            auto folder = co_await (co_await App3Data::DataFolderAsync()).CreateFolderAsync(L"Plugins", CreationCollisionOption::OpenIfExists);
            co_await ui;
            Windows::System::Launcher::LaunchFolderAsync(folder);
        }
        catch (...) {}
        co_return;
    }

    void MainWindow::OpenPluginsFolder_Click(IInspectable const&, RoutedEventArgs const&)
    {
        OpenPluginsFolderAsync();
    }

    winrt::fire_and_forget MainWindow::InstallPluginAsync(hstring path)
    {
        auto ui = apartment_context();
        bool installed = false;
        try
        {
            auto source = co_await StorageFolder::GetFolderFromPathAsync(path);
            installed = co_await App3Data::InstallPlugin(source);
        }
        catch (...) {}
        co_await ui;
        if (installed)
        {
            RefreshCatalogAsync();
            ShowToast(L"插件已安装，侧栏已刷新");
        }
        else
        {
            ShowToast(L"插件安装失败：plugin.json 无效、同名插件已存在或文件不合法");
        }
        co_return;
    }

    void MainWindow::InstallPlugin_Click(IInspectable const&, RoutedEventArgs const&)
    {
        auto path = App3Data::PickFolderDialog();
        if (!path.empty()) InstallPluginAsync(ToHstring(path));
    }

    winrt::fire_and_forget MainWindow::RemovePluginAsync(hstring id)
    {
        auto ui = apartment_context();
        bool removed = false;
        try
        {
            removed = co_await App3Data::RemovePlugin(id);
        }
        catch (...) {}
        co_await ui;
        if (removed)
        {
            RefreshCatalogAsync();
            ShowToast(L"插件已删除");
        }
        else
        {
            ShowToast(L"插件删除失败，请确认插件目录没有被其他程序占用");
        }
        co_return;
    }

    void MainWindow::RefreshPlugins_Click(IInspectable const&, RoutedEventArgs const&)
    {
        RefreshCatalogAsync();
        ShowToast(L"插件列表已刷新");
    }

    void MainWindow::ResetSettings_Click(IInspectable const&, RoutedEventArgs const&)
    {
        App3Data::ClearAllSettings();
        currentToolId_.clear();
        filter_.clear();
        SearchBox().Text(L"");
        LoadSettings();
        BuildDefaultGroups();
        ShowHome();
        RefreshEgg();
        RefreshCatalogAsync();
        ShowToast(L"本地设置已重置");
    }

    winrt::Windows::UI::Color MainWindow::CurrentColor() const
    {
        return penColor_;
    }

    void MainWindow::PenButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        erasing_ = false;
        PenButton().Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 58, 125, 96)));
        EraserButton().Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 36, 41, 50)));
    }

    void MainWindow::EraserButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        erasing_ = true;
        PenButton().Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 36, 41, 50)));
        EraserButton().Background(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255, 58, 125, 96)));
    }

    void MainWindow::BoardColorCombo_SelectionChanged(IInspectable const& sender, SelectionChangedEventArgs const&)
    {
        static const Windows::UI::Color colors[] =
        {
            Windows::UI::Colors::White(), Windows::UI::Colors::Red(), Windows::UI::Colors::LimeGreen(),
            Windows::UI::Colors::DeepSkyBlue(), Windows::UI::Colors::Yellow(), Windows::UI::Colors::MediumPurple(),
            Windows::UI::Colors::Cyan(), Windows::UI::Colors::Black()
        };
        auto index = sender.as<ComboBox>().SelectedIndex();
        if (index >= 0 && index < 8) penColor_ = colors[index];
    }

    void MainWindow::BoardWidthSlider_ValueChanged(IInspectable const& sender,
        winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const&)
    {
        penWidth_ = sender.as<winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBase>().Value();
        std::wostringstream ss;
        ss << (int)penWidth_;
        BoardWidthText().Text(ToHstring(ss.str()));
    }

    void MainWindow::PushUndo()
    {
        undoStack_.push_back(strokes_);
        if (undoStack_.size() > 50) undoStack_.erase(undoStack_.begin());
        redoStack_.clear();
    }

    void MainWindow::AddStrokePoint(Point const& point, bool startNew)
    {
        // 每一笔必须新建 Stroke，否则所有笔画会连成一条折线
        if (startNew || strokes_.empty())
        {
            Stroke stroke;
            stroke.color = CurrentColor();
            stroke.width = penWidth_;
            strokes_.push_back(std::move(stroke));
        }
        strokes_.back().points.push_back(point);
    }

    void MainWindow::EraseAt(Point const& point)
    {
        const double radius = 18.0;
        bool changed = false;
        std::vector<Stroke> remaining;
        for (auto const& stroke : strokes_)
        {
            bool hit = false;
            for (auto const& p : stroke.points)
            {
                auto dx = p.X - point.X;
                auto dy = p.Y - point.Y;
                if (dx * dx + dy * dy < radius * radius) { hit = true; break; }
            }
            if (hit) changed = true;
            else remaining.push_back(stroke);
        }
        if (changed)
        {
            // 只有真正擦掉笔画时才记录撤销点，避免空点一次也污染撤销栈
            if (!eraserUndoPushed_)
            {
                PushUndo();
                eraserUndoPushed_ = true;
            }
            strokes_ = std::move(remaining);
        }
    }

    void MainWindow::RedrawBoard()
    {
        BoardCanvas().Children().Clear();
        for (auto const& stroke : strokes_)
        {
            if (stroke.points.empty()) continue;
            auto brush = SolidColorBrush(stroke.color);
            if (stroke.points.size() == 1)
            {
                // 单点也要可见：画一个圆点，而不是直接跳过
                double diameter = stroke.width < 2.0 ? 2.0 : stroke.width;
                Microsoft::UI::Xaml::Shapes::Ellipse dot;
                dot.Width(diameter);
                dot.Height(diameter);
                dot.Fill(brush);
                Canvas::SetLeft(dot, stroke.points[0].X - diameter / 2.0);
                Canvas::SetTop(dot, stroke.points[0].Y - diameter / 2.0);
                BoardCanvas().Children().Append(dot);
                continue;
            }
            Microsoft::UI::Xaml::Media::PointCollection points;
            for (auto const& p : stroke.points) points.Append(p);
            Microsoft::UI::Xaml::Shapes::Polyline line;
            line.Points(points);
            line.Stroke(brush);
            line.StrokeThickness(stroke.width);
            line.StrokeLineJoin(Microsoft::UI::Xaml::Media::PenLineJoin::Round);
            line.StrokeStartLineCap(Microsoft::UI::Xaml::Media::PenLineCap::Round);
            line.StrokeEndLineCap(Microsoft::UI::Xaml::Media::PenLineCap::Round);
            BoardCanvas().Children().Append(line);
        }
    }

    void MainWindow::Board_PointerPressed(IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e)
    {
        // 已有笔画进行中时忽略第二根指针（触摸屏多指）
        if (activePointerId_ != 0) return;
        auto point = e.GetCurrentPoint(BoardCanvas()).Position();
        activePointerId_ = e.Pointer().PointerId();
        BoardHost().CapturePointer(e.Pointer());
        drawing_ = !erasing_;
        if (erasing_)
        {
            eraserUndoPushed_ = false;
            EraseAt(point);
        }
        else
        {
            PushUndo();
            AddStrokePoint(point, true);
        }
        RedrawBoard();
    }

    void MainWindow::Board_PointerMoved(IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e)
    {
        if (e.Pointer().PointerId() != activePointerId_) return;
        if (!drawing_ && !erasing_) return;
        auto point = e.GetCurrentPoint(BoardCanvas()).Position();
        if (erasing_) EraseAt(point);
        else AddStrokePoint(point, false);
        RedrawBoard();
    }

    void MainWindow::Board_PointerReleased(IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e)
    {
        if (e.Pointer().PointerId() != activePointerId_) return;
        drawing_ = false;
        eraserUndoPushed_ = false;
        activePointerId_ = 0;
        try { BoardHost().ReleasePointerCapture(e.Pointer()); } catch (...) {}
    }

    void MainWindow::UndoButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (undoStack_.empty()) return;
        redoStack_.push_back(strokes_);
        strokes_ = undoStack_.back();
        undoStack_.pop_back();
        RedrawBoard();
    }

    void MainWindow::RedoButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (redoStack_.empty()) return;
        undoStack_.push_back(strokes_);
        strokes_ = redoStack_.back();
        redoStack_.pop_back();
        RedrawBoard();
    }

    void MainWindow::ClearButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (strokes_.empty()) return;
        PushUndo();
        strokes_.clear();
        RedrawBoard();
    }

    winrt::fire_and_forget MainWindow::ExportBoard_ClickAsync()
    {
        auto ui = apartment_context();
        bool failed = false;
        try
        {
            double scale = 1.0;
            try
            {
                // WinUI 3 桌面应用没有 DisplayInformation.GetForCurrentView，改用 XamlRoot 的缩放
                scale = RootGrid().XamlRoot().RasterizationScale();
            }
            catch (...) {}
            if (scale <= 0) scale = 1.0;

            auto root = RootGrid();
            auto width = BoardHost().ActualWidth();
            auto height = BoardHost().ActualHeight();
            auto rootWidth = root.ActualWidth();
            auto rootHeight = root.ActualHeight();
            if (width < 1 || height < 1 || rootWidth < 1 || rootHeight < 1) co_return;

            // RenderAsync 会带上元素相对父级的偏移，直接渲染 BoardHost 会让画面整体下移、顶部透明。
            // 因此渲染根布局，再按白板在根布局中的位置裁剪，得到与屏幕上完全一致的白板图像。
            auto boardOrigin = BoardHost().TransformToVisual(root).TransformPoint(Point{ 0, 0 });
            auto pixelWidth = static_cast<int>(width * scale + 0.5);
            auto pixelHeight = static_cast<int>(height * scale + 0.5);
            auto fullWidth = static_cast<int>(rootWidth * scale + 0.5);
            auto fullHeight = static_cast<int>(rootHeight * scale + 0.5);
            if (pixelWidth < 1 || pixelHeight < 1 || fullWidth < 1 || fullHeight < 1) co_return;

            Microsoft::UI::Xaml::Media::Imaging::RenderTargetBitmap fullBitmap;
            co_await fullBitmap.RenderAsync(root, fullWidth, fullHeight);
            // RenderTargetBitmap 是 XAML 类型，await 后回到线程池线程，需切回 UI 线程读属性
            co_await ui;
            fullWidth = fullBitmap.PixelWidth();
            fullHeight = fullBitmap.PixelHeight();
            auto fullBuffer = co_await fullBitmap.GetPixelsAsync();
            auto fullImage = Windows::Graphics::Imaging::SoftwareBitmap::CreateCopyFromBuffer(
                fullBuffer, Windows::Graphics::Imaging::BitmapPixelFormat::Bgra8,
                fullWidth, fullHeight, Windows::Graphics::Imaging::BitmapAlphaMode::Premultiplied);

            // 整幅根布局先编码到内存，再用 BitmapTransform 精确裁出白板区域
            Windows::Storage::Streams::InMemoryRandomAccessStream fullStream;
            auto fullEncoder = co_await Windows::Graphics::Imaging::BitmapEncoder::CreateAsync(
                Windows::Graphics::Imaging::BitmapEncoder::PngEncoderId(), fullStream);
            fullEncoder.SetSoftwareBitmap(fullImage);
            co_await fullEncoder.FlushAsync();
            fullStream.Seek(0);
            auto decoder = co_await Windows::Graphics::Imaging::BitmapDecoder::CreateAsync(fullStream);

            int cropX = static_cast<int>(boardOrigin.X * scale + 0.5);
            int cropY = static_cast<int>(boardOrigin.Y * scale + 0.5);
            if (cropX < 0) cropX = 0;
            if (cropY < 0) cropY = 0;
            if (cropX >= fullWidth) cropX = fullWidth - 1;
            if (cropY >= fullHeight) cropY = fullHeight - 1;
            int cropWidth = pixelWidth;
            int cropHeight = pixelHeight;
            if (cropWidth > fullWidth - cropX) cropWidth = fullWidth - cropX;
            if (cropHeight > fullHeight - cropY) cropHeight = fullHeight - cropY;
            if (cropWidth < 1 || cropHeight < 1) co_return;

            Windows::Graphics::Imaging::BitmapTransform crop;
            crop.Bounds(Windows::Graphics::Imaging::BitmapBounds{
                static_cast<uint32_t>(cropX), static_cast<uint32_t>(cropY),
                static_cast<uint32_t>(cropWidth), static_cast<uint32_t>(cropHeight) });
            auto pixelData = co_await decoder.GetPixelDataAsync(
                Windows::Graphics::Imaging::BitmapPixelFormat::Bgra8,
                Windows::Graphics::Imaging::BitmapAlphaMode::Premultiplied,
                crop,
                Windows::Graphics::Imaging::ExifOrientationMode::IgnoreExifOrientation,
                Windows::Graphics::Imaging::ColorManagementMode::DoNotColorManage);
            auto bytes = pixelData.DetachPixelData();
            auto croppedBuffer = Windows::Security::Cryptography::CryptographicBuffer::CreateFromByteArray(bytes);
            auto softwareBitmap = Windows::Graphics::Imaging::SoftwareBitmap::CreateCopyFromBuffer(
                croppedBuffer, Windows::Graphics::Imaging::BitmapPixelFormat::Bgra8,
                cropWidth, cropHeight, Windows::Graphics::Imaging::BitmapAlphaMode::Premultiplied);

            Windows::Storage::Streams::InMemoryRandomAccessStream stream;
            auto encoder = co_await Windows::Graphics::Imaging::BitmapEncoder::CreateAsync(
                Windows::Graphics::Imaging::BitmapEncoder::PngEncoderId(), stream);
            encoder.SetSoftwareBitmap(softwareBitmap);
            co_await encoder.FlushAsync();

            stream.Seek(0);
            Windows::Storage::Streams::DataReader reader(stream);
            auto size = static_cast<uint32_t>(stream.Size());
            co_await reader.LoadAsync(size);
            auto pngBuffer = reader.ReadBuffer(size);

            auto folder = co_await (co_await App3Data::DataFolderAsync()).CreateFolderAsync(L"Exports", CreationCollisionOption::OpenIfExists);
            auto file = co_await folder.CreateFileAsync(L"白板.png", CreationCollisionOption::GenerateUniqueName);
            co_await FileIO::WriteBufferAsync(file, pngBuffer);
            co_await ui;
            ShowToast(L"白板已导出：" + ToWide(file.Name()));
        }
        catch (...)
        {
            // co_await 不能出现在 catch 块内，改为置标志后在块外恢复上下文
            failed = true;
        }
        if (failed)
        {
            co_await ui;
            ShowToast(L"白板导出失败");
        }
        co_return;
    }

    void MainWindow::ExportBoard_Click(IInspectable const&, RoutedEventArgs const&)
    {
        ExportBoard_ClickAsync();
    }
}
