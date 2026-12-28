// SPDX-License-Identifier: GPL-2.0-or-later
#include "pch.h"
#include "FileItem.h"
#if __has_include("FileItem.g.cpp")
#include "FileItem.g.cpp"
#endif
#include "Strings.h"

namespace winrt::ExeSqueeze::implementation
{
    FileItem::FileItem(std::filesystem::path const& file) :
        m_name(file.filename().wstring()), m_path(file.wstring())
    {
        m_row.status = L"StatusReading";
    }

    hstring FileItem::Status() const
    {
        return m_row.status.empty() ? hstring{} : exesqueeze::ui::Localized(m_row.status.c_str());
    }

    hstring FileItem::Description() const
    {
        return m_name + L", " + Format() + L", " + Status();
    }

    void FileItem::Update(exesqueeze::app::Row row, bool running)
    {
        m_row = std::move(row);
        m_running = running;
        // An empty name means that every property changed
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{ L"" });
    }
}
