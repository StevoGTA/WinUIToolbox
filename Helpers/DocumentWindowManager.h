//----------------------------------------------------------------------------------------------------------------------
//	DocumentWindowManager.h			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Xaml.h"

#include <functional>

using Window = winrt::Microsoft::UI::Xaml::Window;

//----------------------------------------------------------------------------------------------------------------------
// MARK: DocumentWindowManager
/*
	Document windows: any number can be open, each decides its own size and position, and each can refuse to close
		(one holding unsaved changes).

	add keeps the window until it closes and keeps it from getting smaller than the MinWidth / MinHeight of its
		content.  The window's close button then calls the close request proc, which returns true when the window
		can close right away.  Otherwise it returns false and, later (after asking to save), calls the completion
		proc once with whether the window can close.

	closeAll asks each document window in turn, front-most first, stops at the first that refuses, and returns whether
		all of them closed, running the message loop in the meantime.  Windows that are not document windows are left
		open.

	The app exits when the last document window closes, whatever other windows are open - except while closeAll is
		running, as what follows that is up to its caller.
*/

class DocumentWindowManager {
	// Types
	public:
		typedef	std::function<void(bool canClose)>										CloseRequestCompletionProc;
		typedef	std::function<bool(const CloseRequestCompletionProc& completionProc)>	CloseRequestProc;

	// Methods
	public:
						// Class methods
		static	void	add(Window window, CloseRequestProc closeRequestProc);

		static	bool	closeAll();
};
