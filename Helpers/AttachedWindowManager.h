//----------------------------------------------------------------------------------------------------------------------
//	AttachedWindowManager.h			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Xaml.h"

#include <functional>
#include <set>
#include <string>

using Window = winrt::Microsoft::UI::Xaml::Window;

//----------------------------------------------------------------------------------------------------------------------
// MARK: AttachedWindowManager
/*
	Attached windows: windows that belong to another window (their owner), each identified by an ID.  They stay above
		their owner, are hidden while it is minimized, and do not block it - the owner stays usable while they are
		open.  At most one is open for an ID.

	show creates the window for the ID if there is none open (kept until it closes), or brings the open one forward,
		and returns it either way.  A new window opens where the system places new windows, and stays where it is
		moved.  getWindow returns the open window for the ID, if any.

	closeAllExcept closes all windows except which IDs are given
	closeAll closes them all - closes all windows.

	Size comes from the window's content: its natural width and height, no larger than the screen's work area, beyond
		which the content scrolls.  It resizes as the content's size changes, and cannot be resized by the User.
*/

class AttachedWindowManager {
	// Classes
	private:
		class Internals;

	// Methods
	public:
							// Lifecycle methods
		explicit			AttachedWindowManager(Window owner);
							~AttachedWindowManager();

							// Instance methods
					Window	show(const std::wstring& id, const std::function<Window()>& makeProc);
					Window	getWindow(const std::wstring& id) const;

					void	closeAllExcept(const std::set<std::wstring>& ids);
					void	closeAll();

	// Properties
	private:
		Internals*	mInternals;
};
