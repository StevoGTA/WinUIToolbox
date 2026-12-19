//----------------------------------------------------------------------------------------------------------------------
//	AttachedWindowManager.cpp			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "AttachedWindowManager.h"

#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Microsoft.UI.Xaml.Controls.h"
#include "winrt\Windows.Foundation.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <vector>

using AppWindow = winrt::Microsoft::UI::Windowing::AppWindow;
using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using OverlappedPresenter = winrt::Microsoft::UI::Windowing::OverlappedPresenter;
using ScrollBarVisibility = winrt::Microsoft::UI::Xaml::Controls::ScrollBarVisibility;
using ScrollViewer = winrt::Microsoft::UI::Xaml::Controls::ScrollViewer;
using SizeInt32 = winrt::Windows::Graphics::SizeInt32;
using WindowEventArgs = winrt::Microsoft::UI::Xaml::WindowEventArgs;

//----------------------------------------------------------------------------------------------------------------------
// MARK: AttachedWindowInfo

class AttachedWindowInfo {
	public:
				AttachedWindowInfo(Window window, HWND hWnd) : mWindow(window), mHWnd(hWnd) {}

		void	sizeToContent() const;

		Window				mWindow;
		HWND				mHWnd;

		FrameworkElement	mSizedContent{nullptr};
		winrt::event_token	mSizedContentLayoutUpdatedToken{};
		winrt::event_token	mClosedToken{};
};

//----------------------------------------------------------------------------------------------------------------------
void AttachedWindowInfo::sizeToContent() const
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	winrt::Windows::Foundation::Size	desiredSize = mSizedContent.DesiredSize();
	if ((desiredSize.Width <= 0.0f) || (desiredSize.Height <= 0.0f))
		// Not measured yet
		return;

	double		scale = (double) ::GetDpiForWindow(mHWnd) / (double) USER_DEFAULT_SCREEN_DPI;
	AppWindow	appWindow = mWindow.AppWindow();
	SizeInt32	windowSize = appWindow.Size();

	// Get the window's own chrome - the window's size less the space its content takes.  Once laid out, that space is
	//	the content root's actual size: the content extends into the title bar, so the client area does not tell.
	//	Before then, it is the client area.
	int32_t				chromeWidth;
	int32_t				chromeHeight;
	FrameworkElement	rootContent = mWindow.Content().try_as<FrameworkElement>();
	if ((rootContent != nullptr) && (rootContent.ActualWidth() > 0.0) && (rootContent.ActualHeight() > 0.0)) {
		// Laid out
		chromeWidth = windowSize.Width - (int32_t) std::lround(rootContent.ActualWidth() * scale);
		chromeHeight = windowSize.Height - (int32_t) std::lround(rootContent.ActualHeight() * scale);
	} else {
		// Not laid out yet
		SizeInt32	clientSize = appWindow.ClientSize();
		chromeWidth = windowSize.Width - clientSize.Width;
		chromeHeight = windowSize.Height - clientSize.Height;
	}

	// Get the room on screen - the work area, less the window's own chrome
	MONITORINFO	monitorInfo{sizeof(MONITORINFO)};
	::GetMonitorInfoW(::MonitorFromWindow(mHWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo);

	// Get the desired size in physical pixels, no larger than the room on screen
	int32_t	width =
					(std::min)((int32_t) std::ceil(desiredSize.Width * scale),
							(int32_t) (monitorInfo.rcWork.right - monitorInfo.rcWork.left - chromeWidth));
	int32_t	height =
					(std::min)((int32_t) std::ceil(desiredSize.Height * scale),
							(int32_t) (monitorInfo.rcWork.bottom - monitorInfo.rcWork.top - chromeHeight));

	// Resize if needed
	SizeInt32	size{width + chromeWidth, height + chromeHeight};
	if ((size.Width != windowSize.Width) || (size.Height != windowSize.Height))
		appWindow.Resize(size);
}

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - AttachedWindowManager::Internals

class AttachedWindowManager::Internals {
	public:
				Internals(HWND ownerHWnd) : mOwnerHWnd(ownerHWnd) {}

		void	noteClosed(const std::wstring& id)
					{
						// Find
						auto	iterator = mAttachedWindowInfos.find(id);
						if (iterator == mAttachedWindowInfos.end())
							return;

						// Revoke the content's LayoutUpdated handler, which holds this AttachedWindowInfo (a reference cycle)
						std::shared_ptr<AttachedWindowInfo>	attachedWindowInfo = iterator->second;
						if (attachedWindowInfo->mSizedContent != nullptr)
							attachedWindowInfo->mSizedContent.LayoutUpdated(
									attachedWindowInfo->mSizedContentLayoutUpdatedToken);

						// Remove
						mAttachedWindowInfos.erase(iterator);
					}

		HWND															mOwnerHWnd;
		std::map<std::wstring, std::shared_ptr<AttachedWindowInfo> >	mAttachedWindowInfos;
};

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - AttachedWindowManager

// MARK: Lifecycle methods

//----------------------------------------------------------------------------------------------------------------------
AttachedWindowManager::AttachedWindowManager(Window owner)
//----------------------------------------------------------------------------------------------------------------------
{
	mInternals = new Internals(WindowHelper(owner).getWindowHandle());
}

//----------------------------------------------------------------------------------------------------------------------
AttachedWindowManager::~AttachedWindowManager()
//----------------------------------------------------------------------------------------------------------------------
{
	// Revoke the handlers of any window still open
	for (auto& pair : mInternals->mAttachedWindowInfos) {
		// Revoke handlers
		std::shared_ptr<AttachedWindowInfo>	attachedWindowInfo = pair.second;
		attachedWindowInfo->mWindow.Closed(attachedWindowInfo->mClosedToken);
		if (attachedWindowInfo->mSizedContent != nullptr)
			attachedWindowInfo->mSizedContent.LayoutUpdated(attachedWindowInfo->mSizedContentLayoutUpdatedToken);
	}

	delete mInternals;
}

// MARK: Instance methods

//----------------------------------------------------------------------------------------------------------------------
Window AttachedWindowManager::show(const std::wstring& id, const std::function<Window()>& makeProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Check if already open
	auto	iterator = mInternals->mAttachedWindowInfos.find(id);
	if (iterator != mInternals->mAttachedWindowInfos.end()) {
		// Bring forward
		Window	window = iterator->second->mWindow;
		window.Activate();

		return window;
	}

	// Create
	Window	window = makeProc();
	HWND	hWnd = WindowHelper(window).getWindowHandle();

	// Add to internal tracked infos
	std::shared_ptr<AttachedWindowInfo>	attachedWindowInfo = std::make_shared<AttachedWindowInfo>(window, hWnd);
	mInternals->mAttachedWindowInfos.emplace(id, attachedWindowInfo);

	// Make the window an owned window of the owner
	::SetWindowLongPtrW(hWnd, GWLP_HWNDPARENT, (LONG_PTR) mInternals->mOwnerHWnd);

	// Disable resizing
	OverlappedPresenter	overlappedPresenter = window.AppWindow().Presenter().try_as<OverlappedPresenter>();
	if (overlappedPresenter != nullptr) {
		// Setup
		overlappedPresenter.IsResizable(false);
		overlappedPresenter.IsMinimizable(false);
		overlappedPresenter.IsMaximizable(false);
	}

	// Size to the content
	FrameworkElement	content = window.Content().try_as<FrameworkElement>();
	if (content != nullptr) {
		// Measure without limits and size to it now, so the window is first shown at its size
		attachedWindowInfo->mSizedContent = content;
		content.Measure(
				winrt::Windows::Foundation::Size{std::numeric_limits<float>::infinity(),
						std::numeric_limits<float>::infinity()});
		attachedWindowInfo->sizeToContent();

		// Host the content in a ScrollViewer - it is measured without width or height limits, so its desired size does
		//	not depend on the window's size, and it scrolls once that is more than the room on screen
		ScrollViewer	scrollViewer;
		scrollViewer.HorizontalScrollBarVisibility(ScrollBarVisibility::Auto);
		scrollViewer.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
		window.Content(scrollViewer);
		scrollViewer.Content(content);

		// Resize to the content's desired size after every layout pass
		attachedWindowInfo->mSizedContentLayoutUpdatedToken =
				content.LayoutUpdated([attachedWindowInfo](const IInspectable&, const IInspectable&){
					// Size to content after the layout is updated
					attachedWindowInfo->sizeToContent();
				});
	}

	// Forget the window once it closes
	attachedWindowInfo->mClosedToken =
			window.Closed([internals = mInternals, id](const IInspectable&, const WindowEventArgs&){
				internals->noteClosed(id);
			});

	// Show it
	window.Activate();

	return window;
}

//----------------------------------------------------------------------------------------------------------------------
Window AttachedWindowManager::getWindow(const std::wstring& id) const
//----------------------------------------------------------------------------------------------------------------------
{
	// Find
	auto	iterator = mInternals->mAttachedWindowInfos.find(id);

	return (iterator != mInternals->mAttachedWindowInfos.end()) ? iterator->second->mWindow : Window(nullptr);
}

//----------------------------------------------------------------------------------------------------------------------
void AttachedWindowManager::closeAllExcept(const std::set<std::wstring>& ids)
//----------------------------------------------------------------------------------------------------------------------
{
	// Collect the windows to close first, as closing one removes it
	std::vector<Window>	windows;
	for (auto& pair : mInternals->mAttachedWindowInfos)
		// Check ID
		if (ids.find(pair.first) == ids.end())
			// Close this one
			windows.push_back(pair.second->mWindow);

	// Close
	for (Window& window : windows)
		// Close
		window.Close();
}

//----------------------------------------------------------------------------------------------------------------------
void AttachedWindowManager::closeAll()
//----------------------------------------------------------------------------------------------------------------------
{
	// Close all
	closeAllExcept(std::set<std::wstring>());
}
