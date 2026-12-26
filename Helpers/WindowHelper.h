//----------------------------------------------------------------------------------------------------------------------
//	WindowHelper.h			©2025 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Xaml.h"

#include <functional>
#include <windows.h>
#undef GetCurrentTime

using UIElement = winrt::Microsoft::UI::Xaml::UIElement;
using Window = winrt::Microsoft::UI::Xaml::Window;
using XamlRoot = winrt::Microsoft::UI::Xaml::XamlRoot;

//----------------------------------------------------------------------------------------------------------------------
// MARK: WindowHelper

class WindowHelper {
	// Classes
	private:
		class	Internals;

	// Methods
	public:
									// Lifecycle methods
		explicit					WindowHelper(Window window);
		explicit					WindowHelper(XamlRoot xamlRoot);
		explicit					WindowHelper(UIElement uiElement);
									~WindowHelper();

									// Instance methods
					HWND			getWindowHandle() const;

					WindowHelper&	sizeToContent();
					WindowHelper&	sizeToMinimumContentSize();
					WindowHelper&	enforceMinimumContentSize();

					WindowHelper&	centerOnScreen();

					WindowHelper&	closeOwnedWindows();

	// Properties
	private:
		Internals*	mInternals;
};
