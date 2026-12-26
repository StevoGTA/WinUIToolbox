//----------------------------------------------------------------------------------------------------------------------
//	OwnedWindowPresenter.cpp			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "OwnedWindowPresenter.h"

#include "ButtonHelper.h"
#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Interop.h"
#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Microsoft.UI.Xaml.Controls.h"
#include "winrt\Microsoft.UI.Xaml.Controls.Primitives.h"
#include "winrt\Microsoft.UI.Xaml.Input.h"
#include "winrt\Microsoft.UI.Xaml.Media.h"
#include "winrt\Windows.Foundation.h"
#include "winrt\Windows.Foundation.Collections.h"
#include "winrt\Windows.System.h"
#include "winrt\Windows.UI.h"

#include <algorithm>
#include <cmath>
#include <limits>

using AppWindow = winrt::Microsoft::UI::Windowing::AppWindow;
using AppWindowChangedEventArgs = winrt::Microsoft::UI::Windowing::AppWindowChangedEventArgs;
using Button = winrt::Microsoft::UI::Xaml::Controls::Button;
using Color = winrt::Windows::UI::Color;
using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
using Grid = winrt::Microsoft::UI::Xaml::Controls::Grid;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using KeyboardAccelerator = winrt::Microsoft::UI::Xaml::Input::KeyboardAccelerator;
using KeyboardAcceleratorPlacementMode = winrt::Microsoft::UI::Xaml::Input::KeyboardAcceleratorPlacementMode;
using OverlappedPresenter = winrt::Microsoft::UI::Windowing::OverlappedPresenter;
using PointerRoutedEventArgs = winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs;
using Popup = winrt::Microsoft::UI::Xaml::Controls::Primitives::Popup;
using ScrollBarVisibility = winrt::Microsoft::UI::Xaml::Controls::ScrollBarVisibility;
using ScrollViewer = winrt::Microsoft::UI::Xaml::Controls::ScrollViewer;
using SizeChangedEventArgs = winrt::Microsoft::UI::Xaml::SizeChangedEventArgs;
using SizeInt32 = winrt::Windows::Graphics::SizeInt32;
using SolidColorBrush = winrt::Microsoft::UI::Xaml::Media::SolidColorBrush;
using UIElement = winrt::Microsoft::UI::Xaml::UIElement;
using VirtualKey = winrt::Windows::System::VirtualKey;
using WindowEventArgs = winrt::Microsoft::UI::Xaml::WindowEventArgs;
using XamlRootChangedEventArgs = winrt::Microsoft::UI::Xaml::XamlRootChangedEventArgs;

//----------------------------------------------------------------------------------------------------------------------
// MARK: OwnedWindowController

class OwnedWindowController {
	public:
				OwnedWindowController(XamlRoot ownerXamlRoot, HWND ownerHWND, Window child, HWND childHWND,
						OwnedWindowPresenter::Placement placement) :
					mOwnerXamlRoot(ownerXamlRoot), mOwnerHWND(ownerHWND),
							mOwnerAppWindow(
									AppWindow::GetFromWindowId(winrt::Microsoft::UI::GetWindowIdFromWindow(ownerHWND))),
							mChild(child), mChildHWND(childHWND), mPlacement(placement)
					{}

		void	reposition() const;
		void	updateSmokeLayerSize();
		void	sizeToContent() const;

		XamlRoot						mOwnerXamlRoot;
		HWND							mOwnerHWND;
		AppWindow						mOwnerAppWindow;
		Window							mChild;
		HWND							mChildHWND;
		OwnedWindowPresenter::Placement	mPlacement;

		FrameworkElement				mSizedContent{nullptr};
		winrt::event_token				mSizedContentLayoutUpdatedToken{};

		Popup							mSmokeLayerPopup{nullptr};
		Grid							mSmokeLayerGrid{nullptr};

		winrt::event_token				mOwnerChangedToken{};
		winrt::event_token				mOwnerXamlRootChangedToken{};
		FrameworkElement				mChildContent{nullptr};
		winrt::event_token				mChildSizeChangedToken{};
};

//----------------------------------------------------------------------------------------------------------------------
void OwnedWindowController::reposition() const
{
	// Setup
	RECT	ownerRect;
	RECT	childRect;
	::GetWindowRect(mOwnerHWND, &ownerRect);
	::GetWindowRect(mChildHWND, &childRect);

	int	childWidth = childRect.right - childRect.left;
	int	x = ownerRect.left + ((ownerRect.right - ownerRect.left) - childWidth) / 2;
	int	y;
	if (mPlacement == OwnedWindowPresenter::Placement::kCenteredInOwner) {
		// Centered vertically within the owner
		int	childHeight = childRect.bottom - childRect.top;
		y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - childHeight) / 2;
	} else {
		// Top of the owner's client area (just below the title bar), in screen coordinates
		POINT	ownerClientOrigin = {0, 0};
		::ClientToScreen(mOwnerHWND, &ownerClientOrigin);
		y = ownerClientOrigin.y;
	}

	::SetWindowPos(mChildHWND, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

//----------------------------------------------------------------------------------------------------------------------
void OwnedWindowController::updateSmokeLayerSize()
{
	// Size the smoke layer to the owner content
	if ((mSmokeLayerGrid == nullptr) || (mOwnerXamlRoot == nullptr))
		return;

	winrt::Windows::Foundation::Size	size = mOwnerXamlRoot.Size();
	mSmokeLayerGrid.Width(size.Width);
	mSmokeLayerGrid.Height(size.Height);
}

//----------------------------------------------------------------------------------------------------------------------
void OwnedWindowController::sizeToContent() const
{
	// Setup
	winrt::Windows::Foundation::Size	desiredSize = mSizedContent.DesiredSize();
	if ((desiredSize.Width <= 0.0f) || (desiredSize.Height <= 0.0f))
		// Not measured yet
		return;

	double	scale = (double) ::GetDpiForWindow(mChildHWND) / (double) USER_DEFAULT_SCREEN_DPI;

	// Get the room on screen - the work area's width, and from where the window's top is placed down to the bottom of
	//	the work area, each less the window's own chrome.  An owned window may extend past its owner.
	MONITORINFO	monitorInfo{sizeof(MONITORINFO)};
	::GetMonitorInfoW(::MonitorFromWindow(mOwnerHWND, MONITOR_DEFAULTTONEAREST), &monitorInfo);

	LONG	top = monitorInfo.rcWork.top;
	if (mPlacement == OwnedWindowPresenter::Placement::kCenteredBelowOwnerTitleBar) {
		// Just below the owner's title bar
		POINT	ownerClientOrigin = {0, 0};
		::ClientToScreen(mOwnerHWND, &ownerClientOrigin);
		top = (std::max)(top, ownerClientOrigin.y);
	}

	RECT	childWindowRect;
	::GetWindowRect(mChildHWND, &childWindowRect);

	RECT	childClientRect;
	::GetClientRect(mChildHWND, &childClientRect);

	LONG	chromeWidth =
					(childWindowRect.right - childWindowRect.left) - (childClientRect.right - childClientRect.left);
	LONG	chromeHeight =
					(childWindowRect.bottom - childWindowRect.top) - (childClientRect.bottom - childClientRect.top);

	// Get the desired size in physical pixels, no larger than the room on screen
	int32_t	width =
					(std::min)((int32_t) std::ceil(desiredSize.Width * scale),
							(int32_t) (monitorInfo.rcWork.right - monitorInfo.rcWork.left - chromeWidth));
	int32_t	height =
					(std::min)((int32_t) std::ceil(desiredSize.Height * scale),
							(int32_t) (monitorInfo.rcWork.bottom - top - chromeHeight));

	// Resize if needed
	AppWindow	appWindow = mChild.AppWindow();
	SizeInt32	clientSize = appWindow.ClientSize();
	if ((width != clientSize.Width) || (height != clientSize.Height))
		appWindow.ResizeClient(SizeInt32{width, height});
}

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - OwnedWindowPresenter::Internals

class OwnedWindowPresenter::Internals {
	public:
		Internals(Window window) :
			mWindow(window),
					mModal(true), mSmokeLayerOpacity(0.6),
					mPlacement(OwnedWindowPresenter::Placement::kCenteredBelowOwnerTitleBar), mCommitProc([](){}),
					mCancelProc([](){})
			{}

		Window							mWindow;

		bool							mModal;
		double							mSmokeLayerOpacity;
		OwnedWindowPresenter::Placement	mPlacement;
		std::function<void()>			mCommitProc;
		std::function<void()>			mCancelProc;
		std::function<void()>			mClosedProc;
};

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - OwnedWindowPresenter

// MARK: Lifecycle methods

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter::OwnedWindowPresenter(Window window)
//----------------------------------------------------------------------------------------------------------------------
{
	mInternals = new Internals(window);
}

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter::~OwnedWindowPresenter()
//----------------------------------------------------------------------------------------------------------------------
{
	delete mInternals;
}

// MARK: Instance methods

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter& OwnedWindowPresenter::setModal(bool modal, double smokeLayerOpacity)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	mInternals->mModal = modal;
	mInternals->mSmokeLayerOpacity = smokeLayerOpacity;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter& OwnedWindowPresenter::setPlacement(Placement placement)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	mInternals->mPlacement = placement;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter& OwnedWindowPresenter::setCommitProc(std::function<void()> commitProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	mInternals->mCommitProc = commitProc;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter& OwnedWindowPresenter::setCancelProc(std::function<void()> cancelProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	mInternals->mCancelProc = cancelProc;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
OwnedWindowPresenter& OwnedWindowPresenter::setClosedProc(std::function<void()> closedProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	mInternals->mClosedProc = closedProc;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
void OwnedWindowPresenter::presentFrom(Window owner)
//----------------------------------------------------------------------------------------------------------------------
{
	presentFrom(owner.Content().XamlRoot());
}

//----------------------------------------------------------------------------------------------------------------------
void OwnedWindowPresenter::presentFrom(XamlRoot ownerXamlRoot)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	Window	window = mInternals->mWindow;
	HWND	ownerHWND = WindowHelper(ownerXamlRoot).getWindowHandle();
	HWND	childHWND = WindowHelper(window).getWindowHandle();

	// Keep the window from getting smaller than its content's minimum size
	WindowHelper(window).enforceMinimumContentSize();

	// Create the controller - it holds the window until the window closes, when it is deleted
	OwnedWindowController*	ownedWindowController =
									new OwnedWindowController(ownerXamlRoot, ownerHWND, window, childHWND,
											mInternals->mPlacement);

	// Make the window an OWNED window of the owner (governs z-order / taskbar / minimize only - no size or position
	// limit).  GWLP_HWNDPARENT (-8) sets the OWNER despite the "PARENT" name.
	::SetWindowLongPtrW(childHWND, GWLP_HWNDPARENT, (LONG_PTR) ownerHWND);

	// Wire optional Commit / Cancel buttons if present in the content (before sizing may rehost the content).
	FrameworkElement	content = window.Content().try_as<FrameworkElement>();
	if (content != nullptr) {
		// Commit button (optional)
		Button	commitButton = content.FindName(L"mCommitButton").try_as<Button>();
		if (commitButton != nullptr) {
			std::function<void()>	commitProc = mInternals->mCommitProc;
			ButtonHelper(commitButton).setClickedProc([childHWND, commitProc](){
				// Commit then close (closing reverts the owner UI)
				commitProc();
				::PostMessageW(childHWND, WM_CLOSE, 0, 0);
			});

			// Enter presses it
			KeyboardAccelerator	keyboardAccelerator;
			keyboardAccelerator.Key(VirtualKey::Enter);
			commitButton.KeyboardAccelerators().Append(keyboardAccelerator);
			commitButton.KeyboardAcceleratorPlacementMode(KeyboardAcceleratorPlacementMode::Hidden);
		}
	}
	if (content != nullptr) {
		// Cancel button (optional)
		Button	cancelButton = content.FindName(L"mCancelButton").try_as<Button>();
		if (cancelButton != nullptr) {
			std::function<void()>	cancelProc = mInternals->mCancelProc;
			ButtonHelper(cancelButton).setClickedProc([childHWND, cancelProc](){
				// Cancel then close
				cancelProc();
				::PostMessageW(childHWND, WM_CLOSE, 0, 0);
			});

			// Escape presses it
			KeyboardAccelerator	keyboardAccelerator;
			keyboardAccelerator.Key(VirtualKey::Escape);
			cancelButton.KeyboardAccelerators().Append(keyboardAccelerator);
			cancelButton.KeyboardAcceleratorPlacementMode(KeyboardAcceleratorPlacementMode::Hidden);
		}
	}

	// Size - content with a MinWidth / MinHeight opens at that size and can be resized (and is kept
	//	from getting smaller), and any other content sizes the window to itself.
	AppWindow			appWindow = window.AppWindow();
	OverlappedPresenter	overlappedPresenter = appWindow.Presenter().try_as<OverlappedPresenter>();
	if ((content != nullptr) && ((content.MinWidth() > 0.0) || (content.MinHeight() > 0.0)))
		// Open at the minimum size
		WindowHelper(window).sizeToMinimumContentSize();
	else if (content != nullptr) {
		// Size to the content - which decides the size
		ownedWindowController->mSizedContent = content;

		if (overlappedPresenter != nullptr)
			overlappedPresenter.IsResizable(false);

		// Measure without limits and size to it now, so the window is first shown at its size
		content.Measure(
				winrt::Windows::Foundation::Size{std::numeric_limits<float>::infinity(),
						std::numeric_limits<float>::infinity()});
		ownedWindowController->sizeToContent();

		// Host the content in a ScrollViewer - it is measured without a height limit, so its desired height is all of
		//	it, and it scrolls once that is more than the room on screen
		ScrollViewer	scrollViewer;
		scrollViewer.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
		scrollViewer.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
		window.Content(scrollViewer);
		scrollViewer.Content(content);

		// Follow the content's desired size after every layout pass (resizing changes only the viewport, never the
		//	desired size, so this settles).  This also corrects the first size should measuring before being shown
		//	come up short.
		ownedWindowController->mSizedContentLayoutUpdatedToken =
				content.LayoutUpdated(
						[ownedWindowController](const IInspectable&, const IInspectable&){
							ownedWindowController->sizeToContent();
						});
	}

	// Remove the window's title bar - it is moved only with the owner.  Keep a border so it reads as a distinct
	//	window, and keep the content size (removing the title bar would otherwise hand its height to the content).
	if (overlappedPresenter != nullptr) {
		// Remove title bar
		SizeInt32	clientSize = appWindow.ClientSize();
		overlappedPresenter.SetBorderAndTitleBar(true, false);
		appWindow.ResizeClient(clientSize);
	}

	// Install the modal smoke layer over the owner content.
	if (mInternals->mModal) {
		// Smoke layer: a dark, hit-testable overlay that beeps when clicked (blocks input to the owner content
		//	beneath).
		Color	smokeLayerColor;
		smokeLayerColor.A = (uint8_t) (mInternals->mSmokeLayerOpacity * 255.0);
		smokeLayerColor.R = 0x00;
		smokeLayerColor.G = 0x00;
		smokeLayerColor.B = 0x00;

		ownedWindowController->mSmokeLayerGrid = Grid();
		ownedWindowController->mSmokeLayerGrid.Background(SolidColorBrush(smokeLayerColor));
		ownedWindowController->mSmokeLayerGrid.PointerPressed(
				[](const IInspectable&, const PointerRoutedEventArgs& pointerRoutedEventArgs){
					// Beep - the owner content is disabled while the owned window is showing.
					::MessageBeep(MB_OK);
					pointerRoutedEventArgs.Handled(true);
				});

		// Present through a Popup anchored to the owner XamlRoot - covers the whole content regardless of its root
		//	type (the standard title bar is OS non-client area, so it stays draggable).
		ownedWindowController->mSmokeLayerPopup = Popup();
		ownedWindowController->mSmokeLayerPopup.XamlRoot(ownerXamlRoot);
		ownedWindowController->mSmokeLayerPopup.Child(ownedWindowController->mSmokeLayerGrid);
		ownedWindowController->updateSmokeLayerSize();
		ownedWindowController->mSmokeLayerPopup.IsOpen(true);

		// Keep the smoke layer sized to the owner content
		ownedWindowController->mOwnerXamlRootChangedToken =
				ownerXamlRoot.Changed(
						[ownedWindowController](const XamlRoot&, const XamlRootChangedEventArgs&){
							ownedWindowController->updateSmokeLayerSize();
						});
	}

	// Follow the owner as it is moved or resized.
	ownedWindowController->mOwnerChangedToken =
			ownedWindowController->mOwnerAppWindow.Changed(
					[ownedWindowController](const AppWindow&, const AppWindowChangedEventArgs& args){
						// Reposition on move or resize
						if (args.DidPositionChange() || args.DidSizeChange()) {
							ownedWindowController->reposition();
							ownedWindowController->updateSmokeLayerSize();
						}

						// Where the owner is changes the room we have on screen
						if ((args.DidPositionChange() || args.DidSizeChange()) &&
								(ownedWindowController->mSizedContent != nullptr))
							ownedWindowController->sizeToContent();
					});

	// Re-center when the window's content changes size (e.g. once the minimum content size takes effect).
	ownedWindowController->mChildContent = window.Content().try_as<FrameworkElement>();
	if (ownedWindowController->mChildContent != nullptr)
		ownedWindowController->mChildSizeChangedToken =
				ownedWindowController->mChildContent.SizeChanged(
						[ownedWindowController](const IInspectable&, const SizeChangedEventArgs&){
							ownedWindowController->reposition();
						});

	// When the window closes, revert the owner UI and delete the controller
	std::function<void()>	closedProc = mInternals->mClosedProc;
	window.Closed([ownedWindowController, closedProc](const IInspectable& sender, const WindowEventArgs&){
		// Close the windows presented from this one
		WindowHelper(sender.as<Window>()).closeOwnedWindows();

		// Call proc
		if (closedProc)
			closedProc();

		// Revoke owner follow
		if (ownedWindowController->mOwnerChangedToken.value != 0)
			ownedWindowController->mOwnerAppWindow.Changed(ownedWindowController->mOwnerChangedToken);

		// Revoke child size changed
		if ((ownedWindowController->mChildSizeChangedToken.value != 0) &&
				(ownedWindowController->mChildContent != nullptr))
			ownedWindowController->mChildContent.SizeChanged(ownedWindowController->mChildSizeChangedToken);

		// Revoke size to content
		if ((ownedWindowController->mSizedContentLayoutUpdatedToken.value != 0) &&
				(ownedWindowController->mSizedContent != nullptr))
			ownedWindowController->mSizedContent.LayoutUpdated(
					ownedWindowController->mSizedContentLayoutUpdatedToken);

		// Remove the smoke layer
		if ((ownedWindowController->mOwnerXamlRootChangedToken.value != 0) &&
				(ownedWindowController->mOwnerXamlRoot != nullptr))
			ownedWindowController->mOwnerXamlRoot.Changed(ownedWindowController->mOwnerXamlRootChangedToken);
		if (ownedWindowController->mSmokeLayerPopup != nullptr) {
			// Close the Popup
			ownedWindowController->mSmokeLayerPopup.IsOpen(false);
			ownedWindowController->mSmokeLayerPopup.Child(nullptr);
		}

		// Restore the owner to the foreground
		if (ownedWindowController->mOwnerHWND != nullptr)
			::SetForegroundWindow(ownedWindowController->mOwnerHWND);

		// Cleanup
		delete ownedWindowController;
	});

	// Show it
	window.Activate();

	// Initial placement.
	ownedWindowController->reposition();
}
