//----------------------------------------------------------------------------------------------------------------------
//	OwnedWindowPresenter.h			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Xaml.h"

#include <functional>

using Window = winrt::Microsoft::UI::Xaml::Window;
using XamlRoot = winrt::Microsoft::UI::Xaml::XamlRoot;

//----------------------------------------------------------------------------------------------------------------------
// MARK: OwnedWindowPresenter
/*
	Owned windows: a window that belongs to an owner window - it has no title bar, stays above its owner and moves
		with it.  The presenter is created, set up and told to present in one statement, and the window is kept until
		it closes.

	Size comes from the XAML of the window's content (its root element):
		- MinWidth / MinHeight on the root - the window opens at this size, can be resized, and never gets smaller.
		- Neither on the root - the window sizes itself to its content: its natural width and height (give the root a
			Width when its content stretches), no larger than the screen's work area, beyond which the content
			scrolls.  It follows the content as that changes, and cannot be resized.

	Modal (the default) covers the owner's content with a smoke layer that blocks it until the window closes.

	The button named mCommitButton in the window's content, and Enter, call the commit proc; the button named
		mCancelButton, and Escape, call the cancel proc.  The window closes after either.  Both procs are optional -
		without one, its button just closes the window.  A closed proc is called once the window has closed, however
		that came about.
*/

class OwnedWindowPresenter {
	// Types
	public:
		enum class Placement {
			kCenteredBelowOwnerTitleBar,	// centered horizontally, top just below the owner's title bar (default)
			kCenteredInOwner,				// centered both ways within the owner
		};

	// Classes
	private:
		class	Internals;

	// Methods
	public:
											// Lifecycle methods
		explicit							OwnedWindowPresenter(Window window);
											~OwnedWindowPresenter();

											// Instance methods
					OwnedWindowPresenter&	setModal(bool modal, double smokeLayerOpacity = 0.6);
					OwnedWindowPresenter&	setPlacement(Placement placement);
					OwnedWindowPresenter&	setCommitProc(std::function<void()> commitProc);
					OwnedWindowPresenter&	setCancelProc(std::function<void()> cancelProc);
					OwnedWindowPresenter&	setClosedProc(std::function<void()> closedProc);

					void					presentFrom(Window owner);
					void					presentFrom(XamlRoot ownerXamlRoot);

	// Properties
	private:
		Internals*	mInternals;
};
