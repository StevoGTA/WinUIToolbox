//----------------------------------------------------------------------------------------------------------------------
//	SingleInstanceWindowManager.h			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Xaml.h"

#include <functional>
#include <string_view>

using Window = winrt::Microsoft::UI::Xaml::Window;

//----------------------------------------------------------------------------------------------------------------------
// MARK: SingleInstanceWindowManager
/*
	Single instance windows: at most one of a given window class is open at a time, and none of them keeps the app
		running.  T is the window's projected class.

	show creates the window if there is none of its class open (kept until it closes), or brings the open one forward,
		restoring it if minimized, and returns it either way.

	showAndWait shows the window and returns once it has closed, running the message loop in the meantime with the
		app's other windows disabled.  Hiding the window enables them again until it is shown.

	Size comes from the XAML of the window's content (its root element):
		- MinWidth / MinHeight on the root - the window opens at this size, can be resized, and never gets smaller.
		- Neither on the root - the window opens at its content's natural size and cannot be resized;
			WindowHelper's sizeToContent fits it again after its content changes.
*/

class SingleInstanceWindowManager {
	// Methods
	public:
						// Class methods
						template <typename T>
		static	T		show(const std::function<T()>& makeProc)
							{ return show(winrt::name_of<T>(), [makeProc]() -> Window { return makeProc(); }).as<T>(); }

		static	void	showAndWait(Window window);

	private:
		static	Window	show(std::wstring_view className, const std::function<Window()>& makeProc);
};
