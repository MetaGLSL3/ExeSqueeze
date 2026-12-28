// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace exesqueeze::ui
{
    // Text from Strings/<language>/Resources.resw. UI thread only.
    inline winrt::hstring Localized(wchar_t const* key)
    {
        // Never destroyed: a static WinRT object would be released after COM is shut down
        static auto const loader = new winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader();
        return loader->GetString(key);
    }
}
