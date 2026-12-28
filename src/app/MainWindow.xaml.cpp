// SPDX-License-Identifier: GPL-2.0-or-later
#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Strings.h"
#include "../../third_party/upx/src/version.h"  // macros only

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Windows::ApplicationModel::DataTransfer;
using exesqueeze::ui::Localized;
namespace fs = std::filesystem;

namespace
{
    constexpr wchar_t AppVersion[] = L"1.0.0";
    constexpr wchar_t SourceUrl[] = L"https://github.com/MetaGLSL3/ExeSqueeze";
    constexpr size_t MaxLog = 500'000;    // characters kept in the log panel

    fs::path AppFolder()
    {
        std::wstring buffer(32768, L'\0');
        buffer.resize(GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size())));
        return fs::path(buffer).parent_path();
    }

    fs::path EnginePath() { return AppFolder() / L"ExeSqueeze.Engine.exe"; }

    // Empty if the profile folder is unknown: the settings are then not kept
    fs::path SettingsPath()
    {
        PWSTR folder = nullptr;
        fs::path path;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)))
        {
            path = fs::path(folder) / L"ExeSqueeze" / L"settings.ini";
        }
        CoTaskMemFree(folder);
        return path;
    }

    std::wstring Key(fs::path const& file)
    {
        std::wstring key = file.lexically_normal().wstring();
        for (auto& c : key) c = static_cast<wchar_t>(std::towlower(c));
        return key;
    }

    bool HighContrast()
    {
        HIGHCONTRASTW info{ sizeof(info) };
        return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(info), &info, 0) && (info.dwFlags & HCF_HIGHCONTRASTON);
    }

    bool Checked(CheckBox const& box)
    {
        auto const value = box.IsChecked();
        return value && value.Value();
    }

    // Replaces {0}, {1} in a localized text
    std::wstring Format(wchar_t const* key, std::initializer_list<std::wstring> values)
    {
        std::wstring text{ Localized(key) };
        int index = 0;
        for (auto const& value : values)
        {
            const std::wstring mark = L"{" + std::to_wstring(index++) + L"}";
            if (auto const at = text.find(mark); at != std::wstring::npos) text.replace(at, mark.size(), value);
        }
        return text;
    }
}

namespace winrt::ExeSqueeze::implementation
{
    MainWindow::MainWindow()
    {
        InitializeComponent();
        Title(L"ExeSqueeze");
        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());
        AppWindow().SetIcon(winrt::hstring(AppFolder().wstring() + L"\\app.ico"));
        FileList().ItemsSource(m_items);

        m_settings = exesqueeze::app::LoadSettings(SettingsPath());
        ShowDefaults();
        ApplyDefaults();
        ApplyTheme();
        Root().ActualThemeChanged([this](auto&&, auto&&) { UpdateCaptionButtons(); });
        FillAbout();
        Nav().SelectedItem(FilesItem());
        m_ready = true;

        // Do not leave an engine process running: cancel first, close once it has stopped
        AppWindow().Closing([this](auto&&, Microsoft::UI::Windowing::AppWindowClosingEventArgs const& args)
        {
            if (!m_busy) return;
            args.Cancel(true);
            m_cancel = true;
            m_closeRequested = true;
            if (m_dialog) m_dialog.Hide();
        });
    }

    // ---- Files ----

    void MainWindow::OnDragOver(Windows::Foundation::IInspectable const&, DragEventArgs const& args)
    {
        if (!m_busy && FilesView().Visibility() == Visibility::Visible &&
            args.DataView().Contains(StandardDataFormats::StorageItems()))
        {
            args.AcceptedOperation(DataPackageOperation::Copy);
        }
    }

    fire_and_forget MainWindow::OnDrop(Windows::Foundation::IInspectable, DragEventArgs args)
    {
        auto self = get_strong();
        if (m_busy || !args.DataView().Contains(StandardDataFormats::StorageItems())) co_return;

        auto deferral = args.GetDeferral();
        std::vector<fs::path> paths;
        try
        {
            for (auto const& item : co_await args.DataView().GetStorageItemsAsync())
            {
                // Virtual items (phone, archive view) have no path
                if (!item.Path().empty()) paths.emplace_back(item.Path().c_str());
            }
        }
        catch (hresult_error const& error)
        {
            AppendLog(error.message());
        }
        deferral.Complete();
        AddPaths(std::move(paths));
    }

    fire_and_forget MainWindow::OnAddFiles(Windows::Foundation::IInspectable, RoutedEventArgs)
    {
        auto self = get_strong();
        AddButton().IsEnabled(false);
        std::vector<fs::path> paths;
        try
        {
            // The window id ties the dialog to this window
            Microsoft::Windows::Storage::Pickers::FileOpenPicker picker{ AppWindow().Id() };
            picker.FileTypeFilter().Append(L".exe");
            picker.FileTypeFilter().Append(L".dll");
            for (auto const& file : co_await picker.PickMultipleFilesAsync())
            {
                paths.emplace_back(file.Path().c_str());
            }
        }
        catch (hresult_error const& error)
        {
            AppendLog(error.message());
        }
        UpdateState();
        AddPaths(std::move(paths));
    }

    // Lists the files at once, then fills in their details one by one
    fire_and_forget MainWindow::AddPaths(std::vector<fs::path> paths)
    {
        auto self = get_strong();
        apartment_context ui;
        const exesqueeze::Engine engine{ EnginePath() };
        ++m_loading;
        UpdateState();

        co_await resume_background();
        const auto files = exesqueeze::app::ExpandPaths(paths);
        co_await ui;

        std::vector<std::pair<com_ptr<FileItem>, fs::path>> added;
        for (auto const& file : files)
        {
            if (!m_known.insert(Key(file)).second) continue;
            auto item = make_self<FileItem>(file);
            m_items.Append(*item);
            added.emplace_back(std::move(item), file);
        }
        if (m_items.Size() > 0) EmptyHint().Visibility(Visibility::Collapsed);

        for (auto const& [item, file] : added)
        {
            co_await resume_background();
            exesqueeze::app::Row row;
            try
            {
                row = exesqueeze::app::Describe(engine, file);
            }
            catch (std::exception const&)
            {
                row.status = L"StatusError";
            }
            co_await ui;
            if (!row.log.empty()) AppendLog(file.wstring() + L"\n" + std::wstring{ to_hstring(row.log) });
            item->Update(std::move(row));
        }
        --m_loading;
        UpdateState();
    }

    // ---- Options and actions ----

    Windows::Foundation::IAsyncOperation<hstring> MainWindow::PickFolder()
    {
        auto self = get_strong();
        hstring path;
        try
        {
            Microsoft::Windows::Storage::Pickers::FolderPicker picker{ AppWindow().Id() };
            if (auto const folder = co_await picker.PickSingleFolderAsync()) path = folder.Path();
        }
        catch (hresult_error const& error)
        {
            AppendLog(error.message());
        }
        co_return path;
    }

    void MainWindow::SetOutputDir(fs::path const& folder)
    {
        m_outputDir = folder;
        OutputBox().Text(folder.wstring());
        BackupBox().IsEnabled(folder.empty());  // with an output folder the source is not modified
    }

    fire_and_forget MainWindow::OnBrowse(Windows::Foundation::IInspectable, RoutedEventArgs)
    {
        auto self = get_strong();
        BrowseButton().IsEnabled(false);
        const hstring folder = co_await PickFolder();
        if (!folder.empty()) SetOutputDir(folder.c_str());
        BrowseButton().IsEnabled(true);
    }

    void MainWindow::OnClearOutput(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        SetOutputDir({});
    }

    void MainWindow::OnCompress(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Run(exesqueeze::app::Action::Compress);
    }

    void MainWindow::OnDecompress(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Run(exesqueeze::app::Action::Decompress);
    }

    void MainWindow::OnTest(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        Run(exesqueeze::app::Action::Test);
    }

    void MainWindow::OnCancel(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_cancel = true;
        CancelButton().IsEnabled(false);
    }

    exesqueeze::app::Options MainWindow::ReadOptions()
    {
        exesqueeze::app::Options options;
        const int index = LevelBox().SelectedIndex();  // 0 to 8: levels 1 to 9, then --best
        options.safe.compression.best = index == 9;
        if (index >= 0 && index < 9) options.safe.compression.level = index + 1;
        options.safe.compression.brute = Checked(BruteBox());
        options.safe.compression.ultraBrute = Checked(UltraBruteBox());
        options.safe.compression.lzma = Checked(LzmaBox());
        options.safe.backup = Checked(BackupBox());
        options.outputDir = m_outputDir;
        return options;
    }

    std::vector<com_ptr<FileItem>> MainWindow::Targets()
    {
        auto const selected = FileList().SelectedItems();
        std::vector<com_ptr<FileItem>> targets;
        auto add = [&](Windows::Foundation::IInspectable const& value)
        {
            com_ptr<FileItem> item;
            item.copy_from(get_self<FileItem>(value.as<winrt::ExeSqueeze::FileItem>()));
            targets.push_back(std::move(item));
        };
        if (selected.Size() > 0)
        {
            for (auto const& value : selected) add(value);
        }
        else
        {
            for (auto const& value : m_items) add(value);
        }
        return targets;
    }

    void MainWindow::UpdateState()
    {
        const bool ready = !m_busy && m_loading == 0 && m_items.Size() > 0;
        CompressButton().IsEnabled(ready);
        DecompressButton().IsEnabled(ready);
        TestButton().IsEnabled(ready);
        CancelButton().IsEnabled(m_busy);
        AddButton().IsEnabled(!m_busy);
        OptionsHost().IsEnabled(!m_busy);
    }

    // Files are processed one at a time
    fire_and_forget MainWindow::Run(exesqueeze::app::Action action)
    {
        auto self = get_strong();
        if (m_busy || m_loading > 0) co_return;
        const auto targets = Targets();
        if (targets.empty()) co_return;

        auto options = ReadOptions();
        const exesqueeze::Engine engine{ EnginePath() };
        std::vector<fs::path> files;
        for (auto const& item : targets) files.emplace_back(item->Path().c_str());

        apartment_context ui;
        m_busy = true;
        m_cancel = false;
        UpdateState();

        // Both actions that rewrite a file lose its signature: ask first
        if (action != exesqueeze::app::Action::Test)
        {
            co_await resume_background();
            const auto signedCount = std::count_if(files.begin(), files.end(),
                [](fs::path const& file) { return exesqueeze::ReadPeInfo(file).isSigned; });
            co_await ui;

            if (signedCount > 0 && !m_cancel)
            {
                auto answer = ContentDialogResult::None;
                try
                {
                    ContentDialog dialog;
                    dialog.XamlRoot(Root().XamlRoot());
                    dialog.RequestedTheme(Root().ActualTheme());
                    dialog.Title(box_value(Localized(L"SignedTitle")));
                    dialog.Content(box_value(Format(L"SignedMessage", { std::to_wstring(signedCount) })));
                    dialog.PrimaryButtonText(Localized(L"SignedContinue"));
                    dialog.SecondaryButtonText(Localized(L"SignedSkip"));
                    dialog.CloseButtonText(Localized(L"SignedCancel"));
                    dialog.DefaultButton(ContentDialogButton::Close);
                    m_dialog = dialog;
                    answer = co_await dialog.ShowAsync();
                }
                catch (hresult_error const& error)
                {
                    AppendLog(error.message());
                }
                m_dialog = nullptr;
                if (answer == ContentDialogResult::Primary) options.safe.allowSigned = true;
                else if (answer != ContentDialogResult::Secondary) m_cancel = true;
            }
        }

        const wchar_t* const running = action == exesqueeze::app::Action::Compress ? L"StatusCompressing"
            : action == exesqueeze::app::Action::Decompress ? L"StatusDecompressing"
            : L"StatusTesting";
        const auto total = targets.size();
        size_t done = 0;
        auto showProgress = [&]
        {
            OverallBar().Value(static_cast<double>(done));
            SummaryText().Text(Format(L"Progress", { std::to_wstring(done), std::to_wstring(total) }));
        };
        if (!m_cancel)
        {
            OverallBar().Maximum(static_cast<double>(total));
            OverallPanel().Visibility(Visibility::Visible);
            showProgress();
        }

        for (size_t i = 0; i < total && !m_cancel; ++i)
        {
            auto const& item = targets[i];
            auto row = item->Data();
            auto pending = row;
            pending.status = running;
            item->Update(std::move(pending), true);
            row.log.clear();

            co_await resume_background();
            try
            {
                exesqueeze::app::Execute(engine, action, files[i], options, &m_cancel, row);
            }
            catch (std::exception const&)
            {
                row.status = L"StatusError";
            }
            co_await ui;

            const std::wstring output{ to_hstring(row.log) };
            item->Update(std::move(row));
            AppendLog(files[i].wstring() + L": " + std::wstring{ item->Status() });
            if (!output.empty()) AppendLog(output);
            ++done;
            showProgress();
        }

        m_busy = false;
        UpdateState();
        if (m_closeRequested)
        {
            Close();
        }
        else if (done > 0)
        {
            // Tell screen readers that the batch is over
            if (auto const peer = Automation::Peers::FrameworkElementAutomationPeer::CreatePeerForElement(SummaryText()))
            {
                peer.RaiseAutomationEvent(Automation::Peers::AutomationEvents::LiveRegionChanged);
            }
        }
    }

    // ---- Log ----

    void MainWindow::AppendLog(std::wstring_view line)
    {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        wchar_t time[16];
        swprintf_s(time, L"%02d:%02d:%02d  ", now.wHour, now.wMinute, now.wSecond);
        m_log += time;
        for (wchar_t c : line)
        {
            if (c == L'\n') m_log += L"\r\n";
            else if (c != L'\r') m_log += c;
        }
        m_log += L"\r\n";
        if (m_log.size() > MaxLog) m_log.erase(0, m_log.size() - MaxLog);
        LogBox().Text(m_log);
    }

    void MainWindow::OnCopyLog(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        try
        {
            DataPackage data;
            data.SetText(m_log);
            Clipboard::SetContent(data);
        }
        catch (hresult_error const& error)  // the clipboard can be held by another program
        {
            AppendLog(error.message());
        }
    }

    fire_and_forget MainWindow::OnExportLog(Windows::Foundation::IInspectable, RoutedEventArgs)
    {
        auto self = get_strong();
        ExportButton().IsEnabled(false);
        try
        {
            Microsoft::Windows::Storage::Pickers::FileSavePicker picker{ AppWindow().Id() };
            picker.FileTypeChoices().Insert(Localized(L"LogFileType"),
                single_threaded_vector<hstring>({ L".txt" }));
            picker.SuggestedFileName(L"ExeSqueeze-log");
            if (auto const file = co_await picker.PickSaveFileAsync())
            {
                std::ofstream out(fs::path(file.Path().c_str()), std::ios::binary);
                out << to_string(m_log);  // UTF-8
                out.flush();
                if (!out) AppendLog(Localized(L"LogExportFailed"));
            }
        }
        catch (hresult_error const& error)
        {
            AppendLog(error.message());
        }
        ExportButton().IsEnabled(true);
    }

    void MainWindow::OnClearLog(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_log.clear();
        LogBox().Text(L"");
    }

    // ---- Pages and settings ----

    void MainWindow::OnNavigation(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        const bool settings = args.IsSettingsSelected();
        const bool about = !settings && args.SelectedItem() == AboutItem().as<Windows::Foundation::IInspectable>();
        auto show = [](bool visible) { return visible ? Visibility::Visible : Visibility::Collapsed; };
        FilesView().Visibility(show(!settings && !about));
        SettingsView().Visibility(show(settings));
        AboutView().Visibility(show(about));
    }

    void MainWindow::ShowDefaults()
    {
        ThemeBox().SelectedIndex(m_settings.theme);
        DefaultLevelBox().SelectedIndex(m_settings.level);
        DefaultBruteBox().IsChecked(m_settings.brute);
        DefaultUltraBruteBox().IsChecked(m_settings.ultraBrute);
        DefaultLzmaBox().IsChecked(m_settings.lzma);
        DefaultBackupBox().IsChecked(m_settings.backup);
        DefaultOutputBox().Text(m_settings.outputDir.wstring());
    }

    void MainWindow::ApplyDefaults()
    {
        LevelBox().SelectedIndex(m_settings.level);
        BruteBox().IsChecked(m_settings.brute);
        UltraBruteBox().IsChecked(m_settings.ultraBrute);
        LzmaBox().IsChecked(m_settings.lzma);
        BackupBox().IsChecked(m_settings.backup);
        SetOutputDir(m_settings.outputDir);
    }

    void MainWindow::SaveDefaults()
    {
        const auto path = SettingsPath();
        if (path.empty() || !exesqueeze::app::SaveSettings(path, m_settings))
        {
            AppendLog(Localized(L"SettingsSaveFailed"));
        }
    }

    void MainWindow::OnDefaultSelected(Windows::Foundation::IInspectable const&, SelectionChangedEventArgs const&)
    {
        if (!m_ready) return;
        const int theme = ThemeBox().SelectedIndex();
        const int level = DefaultLevelBox().SelectedIndex();
        const bool levelChanged = level >= 0 && level != m_settings.level;
        if (theme >= 0) m_settings.theme = theme;
        if (level >= 0) m_settings.level = level;
        ApplyTheme();
        if (levelChanged) LevelBox().SelectedIndex(level);
        SaveDefaults();
    }

    void MainWindow::OnDefaultClicked(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_settings.brute = Checked(DefaultBruteBox());
        m_settings.ultraBrute = Checked(DefaultUltraBruteBox());
        m_settings.lzma = Checked(DefaultLzmaBox());
        m_settings.backup = Checked(DefaultBackupBox());
        ApplyDefaults();
        SaveDefaults();
    }

    fire_and_forget MainWindow::OnBrowseDefault(Windows::Foundation::IInspectable, RoutedEventArgs)
    {
        auto self = get_strong();
        DefaultBrowseButton().IsEnabled(false);
        const hstring folder = co_await PickFolder();
        if (!folder.empty())
        {
            m_settings.outputDir = folder.c_str();
            DefaultOutputBox().Text(folder);
            SetOutputDir(m_settings.outputDir);
            SaveDefaults();
        }
        DefaultBrowseButton().IsEnabled(true);
    }

    void MainWindow::OnClearDefaultOutput(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_settings.outputDir.clear();
        DefaultOutputBox().Text(L"");
        SetOutputDir({});
        SaveDefaults();
    }

    // High contrast is chosen by Windows and takes precedence over this setting
    void MainWindow::ApplyTheme()
    {
        Root().RequestedTheme(m_settings.theme == 1 ? ElementTheme::Light
            : m_settings.theme == 2 ? ElementTheme::Dark
            : ElementTheme::Default);
        UpdateCaptionButtons();
    }

    // The system draws the caption buttons: match them to a forced theme
    void MainWindow::UpdateCaptionButtons()
    {
        auto const titleBar = AppWindow().TitleBar();
        if (m_settings.theme == 0 || HighContrast())
        {
            titleBar.ButtonForegroundColor(nullptr);
            return;
        }
        titleBar.ButtonForegroundColor(m_settings.theme == 2 ? Microsoft::UI::Colors::White()
                                                             : Microsoft::UI::Colors::Black());
    }

    // ---- About ----

    void MainWindow::FillAbout()
    {
        VersionText().Text(Format(L"AboutVersion", { AppVersion }));
        UpxText().Text(Format(L"AboutUpx", { std::wstring{ to_hstring(std::string_view{ UPX_VERSION_STRING }) } }));
        if (SourceUrl[0] != L'\0')
        {
            SourceLink().NavigateUri(Windows::Foundation::Uri{ SourceUrl });
            SourceLink().Visibility(Visibility::Visible);
        }

        // Copied next to the executable by the build
        const fs::path folder = AppFolder();
        std::error_code ec;
        for (auto const& name : { L"LICENSE", L"THIRD_PARTY_NOTICES.md" })
        {
            if (fs::is_regular_file(folder / name, ec)) m_licenses.push_back(folder / name);
        }
        for (fs::directory_iterator it(folder / L"licenses", ec), end; !ec && it != end; it.increment(ec))
        {
            m_licenses.push_back(it->path());
        }
        for (auto const& file : m_licenses)
        {
            LicenseBox().Items().Append(box_value(file.filename().wstring()));
        }
        if (!m_licenses.empty()) LicenseBox().SelectedIndex(0);
    }

    void MainWindow::OnLicenseSelected(Windows::Foundation::IInspectable const&, SelectionChangedEventArgs const&)
    {
        const int index = LicenseBox().SelectedIndex();
        if (index < 0 || static_cast<size_t>(index) >= m_licenses.size()) return;
        std::ifstream in(m_licenses[index], std::ios::binary);
        const std::string text{ std::istreambuf_iterator<char>(in), {} };
        try
        {
            LicenseViewer().Text(to_hstring(text));
        }
        catch (hresult_error const& error)  // not UTF-8
        {
            AppendLog(error.message());
        }
    }
}
