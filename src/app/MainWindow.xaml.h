// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "MainWindow.g.h"
#include "FileItem.h"
#include "Settings.h"

#include <atomic>
#include <set>
#include <string>
#include <vector>

namespace winrt::ExeSqueeze::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        // XAML event handlers
        void OnDragOver(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::DragEventArgs const& args);
        fire_and_forget OnDrop(Windows::Foundation::IInspectable, Microsoft::UI::Xaml::DragEventArgs args);
        fire_and_forget OnAddFiles(Windows::Foundation::IInspectable, Microsoft::UI::Xaml::RoutedEventArgs);
        fire_and_forget OnBrowse(Windows::Foundation::IInspectable, Microsoft::UI::Xaml::RoutedEventArgs);
        void OnClearOutput(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCompress(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnDecompress(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnTest(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCancel(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCopyLog(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        fire_and_forget OnExportLog(Windows::Foundation::IInspectable, Microsoft::UI::Xaml::RoutedEventArgs);
        void OnClearLog(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnNavigation(Microsoft::UI::Xaml::Controls::NavigationView const&,
            Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);
        void OnDefaultSelected(Windows::Foundation::IInspectable const&,
            Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
        void OnDefaultClicked(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        fire_and_forget OnBrowseDefault(Windows::Foundation::IInspectable, Microsoft::UI::Xaml::RoutedEventArgs);
        void OnClearDefaultOutput(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnLicenseSelected(Windows::Foundation::IInspectable const&,
            Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);

    private:
        fire_and_forget AddPaths(std::vector<std::filesystem::path> paths);
        fire_and_forget Run(exesqueeze::app::Action action);
        Windows::Foundation::IAsyncOperation<hstring> PickFolder();  // empty when dismissed
        exesqueeze::app::Options ReadOptions();
        std::vector<com_ptr<FileItem>> Targets();  // the selected rows, or all of them
        void UpdateState();

        void ShowDefaults();   // settings page
        void ApplyDefaults();  // options panel
        void SaveDefaults();
        void SetOutputDir(std::filesystem::path const& folder);
        void ApplyTheme();
        void UpdateCaptionButtons();
        void FillAbout();
        void AppendLog(std::wstring_view line);

        Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> m_items{
            single_threaded_observable_vector<Windows::Foundation::IInspectable>() };
        std::set<std::wstring> m_known;  // lower-case paths already listed
        std::vector<std::filesystem::path> m_licenses;
        std::filesystem::path m_outputDir;
        exesqueeze::app::Settings m_settings;
        std::wstring m_log;
        Microsoft::UI::Xaml::Controls::ContentDialog m_dialog{ nullptr };
        std::atomic<bool> m_cancel{ false };
        int m_loading = 0;  // AddPaths calls still reading files
        bool m_busy = false;
        bool m_closeRequested = false;
        bool m_ready = false;  // false while the controls are being filled
    };
}

namespace winrt::ExeSqueeze::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
