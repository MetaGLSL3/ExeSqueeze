// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace exesqueeze::ui
{
    // Text from Strings/<language>/Resources.resw. UI thread only.
    inline winrt::hstring Localized(wchar_t const* key)
    {
        static winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader loader;
        return loader->GetString(key);
    }
}
