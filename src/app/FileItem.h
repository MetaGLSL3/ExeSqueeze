// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "FileItem.g.h"
#include "FileList.h"

namespace winrt::ExeSqueeze::implementation
{
    // One row of the file list. Used on the UI thread only.
    struct FileItem : FileItemT<FileItem>
    {
        explicit FileItem(std::filesystem::path const& file);

        hstring Name() const { return m_name; }
        hstring Path() const { return m_path; }
        hstring Format() const { return hstring{ m_row.format }; }
        hstring OriginalSize() const { return hstring{ m_row.originalSize }; }
        hstring NewSize() const { return hstring{ m_row.newSize }; }
        hstring Ratio() const { return hstring{ m_row.ratio }; }
        hstring Status() const;
        hstring Description() const;  // read by screen readers
        bool IsRunning() const { return m_running; }

        exesqueeze::app::Row const& Data() const { return m_row; }
        void Update(exesqueeze::app::Row row, bool running = false);

        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler)
        {
            return m_propertyChanged.add(handler);
        }
        void PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }

    private:
        hstring m_name;
        hstring m_path;
        exesqueeze::app::Row m_row;
        bool m_running = false;
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}
