#pragma once
#include "MainWindow.g.h"
#include "ToolData.h"
#include <vector>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Windows.UI.h>

namespace winrt::App3::implementation
{
    struct Stroke
    {
        std::vector<winrt::Windows::Foundation::Point> points;
        winrt::Windows::UI::Color color{};
        double width = 4.0;
    };

    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        void OnLoaded(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void HomeButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void CollapseButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void SearchBox_TextChanged(winrt::Microsoft::UI::Xaml::Controls::AutoSuggestBox const& sender, winrt::Microsoft::UI::Xaml::Controls::AutoSuggestBoxTextChangedEventArgs const& args);
        void QuickBoard_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void QuickPlugins_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);

        void PenButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void EraserButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void UndoButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void RedoButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ClearButton_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ExportBoard_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void BoardColorCombo_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void BoardWidthSlider_ValueChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& e);
        void Board_PointerPressed(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e);
        void Board_PointerMoved(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e);
        void Board_PointerReleased(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e);

        void ThemeCombo_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void StartupCombo_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& e);
        void MirrorCompensationCheck_Changed(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        winrt::fire_and_forget OpenDataFolder_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void OpenPluginsFolder_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void InstallPlugin_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void RefreshPlugins_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ResetSettings_Click(winrt::Windows::Foundation::IInspectable const& sender, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);

    private:
        App3Data::Catalog catalog_;
        std::wstring currentToolId_;
        std::wstring pendingWebToolId_;
        std::wstring pendingExternalToolId_;
        std::wstring filter_;
        bool sidebarCollapsed_ = false;
        bool webInitialized_ = false;
        bool webInitializing_ = false;
        bool externalInitialized_ = false;
        bool externalInitializing_ = false;
        winrt::Microsoft::UI::Xaml::DispatcherTimer toastTimer_;

        // 原生白板状态
        std::vector<Stroke> strokes_;
        std::vector<std::vector<Stroke>> undoStack_;
        std::vector<std::vector<Stroke>> redoStack_;
        bool drawing_ = false;
        bool erasing_ = false;
        bool eraserUndoPushed_ = false;
        uint32_t activePointerId_ = 0;
        winrt::Windows::UI::Color penColor_{};
        double penWidth_ = 4.0;

        winrt::fire_and_forget RefreshCatalogAsync();
        winrt::fire_and_forget InitializeWebAsync();
        winrt::fire_and_forget InitializeExternalAsync();
        winrt::fire_and_forget ShowToolAsync(App3Data::ToolItem item);
        winrt::fire_and_forget SavePngAsync(winrt::hstring dataUrl, winrt::hstring name);
        winrt::fire_and_forget ExportBoard_ClickAsync();
        winrt::fire_and_forget OpenPluginsFolderAsync();
        winrt::fire_and_forget InstallPluginAsync(winrt::hstring path);
        winrt::fire_and_forget RemovePluginAsync(winrt::hstring id);

        void OnWebMessage(winrt::Microsoft::Web::WebView2::Core::CoreWebView2 const& sender, winrt::Microsoft::Web::WebView2::Core::CoreWebView2WebMessageReceivedEventArgs const& args);
        void ApplyTitleBar();
        void LoadSettings();
        void SaveNavigationState();
        void ApplySidebarState();
        void BuildSidebar();
        void BuildRecent();
        void BuildDefaultGroups();
        void BuildPluginList();
        std::vector<App3Data::ToolItem const*> FindTools(std::wstring_view name) const;
        App3Data::ToolItem const* FindToolById(std::wstring_view id) const;
        void ShowHome();
        void ShowEmpty(std::wstring_view groupName);
        void ShowSettingsView(std::wstring_view section);
        void ShowToast(std::wstring_view message);
        bool IsEggUnlocked() const;
        void RefreshEgg();
        void SelectViews(int view);
        void EnsureWebEnv();

        void PushUndo();
        void RedrawBoard();
        void AddStrokePoint(winrt::Windows::Foundation::Point const& point, bool startNew);
        void EraseAt(winrt::Windows::Foundation::Point const& point);
        winrt::Windows::UI::Color CurrentColor() const;
        static std::wstring ToolsRoot();
        static winrt::hstring FileUri(std::wstring_view path);
    };
}

namespace winrt::App3::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
