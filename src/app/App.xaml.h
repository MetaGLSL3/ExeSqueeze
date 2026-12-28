// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "App.xaml.g.h"

namespace winrt::ExeSqueeze::implementation
{
    struct App : AppT<App>
    {
        App();
        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

    private:
        Microsoft::UI::Xaml::Window window{ nullptr };
    };
}
