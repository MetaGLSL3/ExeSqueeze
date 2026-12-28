// SPDX-License-Identifier: GPL-2.0-or-later
#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"

namespace winrt::ExeSqueeze::implementation
{
    App::App()
    {
        InitializeComponent();
    }

    void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
    {
        window = make<MainWindow>();
        window.Activate();
    }
}
