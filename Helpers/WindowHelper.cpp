//----------------------------------------------------------------------------------------------------------------------
//	WindowHelper.cpp			©2025 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Content.h"
#include "winrt\Microsoft.UI.Interop.h"
#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Windows.Foundation.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#pragma comment(lib, "comctl32.lib")

using AppWindow = winrt::Microsoft::UI::Windowing::AppWindow;
using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
using SizeInt32 = winrt::Windows::Graphics::SizeInt32;

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - WindowHelper::Internals

class WindowHelper::Internals {
	public:
		struct MinimumContentSize {
			double	mWidth;
			double	mHeight;
		};

	public:
									Internals(HWND hWnd, UIElement content) :
										mHWnd(hWnd), mContent(content)
										{}

		static	LRESULT CALLBACK	minimumContentSizeSubclassProc(HWND hWnd, UINT message, WPARAM wParam,
											LPARAM lParam, UINT_PTR subclassID, DWORD_PTR refData)
										{
											// Setup
											const	MinimumContentSize&	minimumContentSize =
																				*((MinimumContentSize*) refData);

											// Check message
											switch (message) {
												case WM_GETMINMAXINFO: {
													// Let the window have its say first - ours only ever enlarges it
													LRESULT	result = ::DefSubclassProc(hWnd, message, wParam, lParam);

													// Setup - the content size in physical pixels at the window's
													//	current scale, grown by the window's actual frame (which
													//	has no title bar when the content draws its own).  Asked at
													//	every resize, so it always matches the display.
													double	scale =
																	(double) ::GetDpiForWindow(hWnd) /
																			(double) USER_DEFAULT_SCREEN_DPI;

													RECT	windowRect;
													RECT	clientRect;
													::GetWindowRect(hWnd, &windowRect);
													::GetClientRect(hWnd, &clientRect);

													// Update
													MINMAXINFO*	minMaxInfo = (MINMAXINFO*) lParam;
													minMaxInfo->ptMinTrackSize.x =
															(std::max)(minMaxInfo->ptMinTrackSize.x,
																	(LONG) std::ceil(minimumContentSize.mWidth * scale) +
																			(windowRect.right - windowRect.left) -
																			(clientRect.right - clientRect.left));
													minMaxInfo->ptMinTrackSize.y =
															(std::max)(minMaxInfo->ptMinTrackSize.y,
																	(LONG) std::ceil(minimumContentSize.mHeight * scale) +
																			(windowRect.bottom - windowRect.top) -
																			(clientRect.bottom - clientRect.top));

													return result;
												}

												case WM_NCDESTROY:
													// Cleanup
													::RemoveWindowSubclass(hWnd, minimumContentSizeSubclassProc,
															subclassID);
													delete (MinimumContentSize*) refData;
													break;

												default:
													break;
											}

											return ::DefSubclassProc(hWnd, message, wParam, lParam);
										}

		HWND		mHWnd;
		UIElement	mContent;
};

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - WindowHelper

// MARK: Lifecycle methods

//----------------------------------------------------------------------------------------------------------------------
WindowHelper::WindowHelper(Window window)
//----------------------------------------------------------------------------------------------------------------------
{
	mInternals = new Internals(winrt::Microsoft::UI::GetWindowFromWindowId(window.AppWindow().Id()), window.Content());
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper::WindowHelper(XamlRoot xamlRoot)
//----------------------------------------------------------------------------------------------------------------------
{
	mInternals =
			new Internals(
					winrt::Microsoft::UI::GetWindowFromWindowId(xamlRoot.ContentIslandEnvironment().AppWindowId()),
					xamlRoot.Content());
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper::WindowHelper(UIElement uiElement) : WindowHelper(uiElement.XamlRoot())
//----------------------------------------------------------------------------------------------------------------------
{
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper::~WindowHelper()
//----------------------------------------------------------------------------------------------------------------------
{
	delete mInternals;
}

// MARK: Instance methods

//----------------------------------------------------------------------------------------------------------------------
HWND WindowHelper::getWindowHandle() const
//----------------------------------------------------------------------------------------------------------------------
{
	return mInternals->mHWnd;
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper& WindowHelper::sizeToContent()
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	FrameworkElement	content = mInternals->mContent.try_as<FrameworkElement>();
	if (content == nullptr)
		// Nothing to size to
		return *this;

	double	scale = (double) ::GetDpiForWindow(mInternals->mHWnd) / (double) USER_DEFAULT_SCREEN_DPI;

	// Measure without limits
	content.Measure(
			winrt::Windows::Foundation::Size{std::numeric_limits<float>::infinity(),
					std::numeric_limits<float>::infinity()});

	// Resize
	winrt::Windows::Foundation::Size	desiredSize = content.DesiredSize();
	AppWindow							appWindow =
												AppWindow::GetFromWindowId(
														winrt::Microsoft::UI::GetWindowIdFromWindow(mInternals->mHWnd));
	SizeInt32							size = appWindow.Size();
	SizeInt32							clientSize = appWindow.ClientSize();
	appWindow.Resize(
			SizeInt32{(int32_t) std::ceil(desiredSize.Width * scale) + size.Width - clientSize.Width,
					(int32_t) std::ceil(desiredSize.Height * scale) + size.Height - clientSize.Height});

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper& WindowHelper::sizeToMinimumContentSize()
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	FrameworkElement	content = mInternals->mContent.try_as<FrameworkElement>();
	if ((content == nullptr) || ((content.MinWidth() <= 0.0) && (content.MinHeight() <= 0.0)))
		// No minimum
		return *this;

	double		scale = (double) ::GetDpiForWindow(mInternals->mHWnd) / (double) USER_DEFAULT_SCREEN_DPI;
	AppWindow	appWindow = AppWindow::GetFromWindowId(winrt::Microsoft::UI::GetWindowIdFromWindow(mInternals->mHWnd));
	SizeInt32	size = appWindow.Size();
	SizeInt32	clientSize = appWindow.ClientSize();

	// Resize
	appWindow.Resize(
			SizeInt32{
					(content.MinWidth() > 0.0) ?
							(int32_t) std::ceil(content.MinWidth() * scale) + size.Width - clientSize.Width : size.Width,
					(content.MinHeight() > 0.0) ?
							(int32_t) std::ceil(content.MinHeight() * scale) + size.Height - clientSize.Height :
							size.Height});

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper& WindowHelper::enforceMinimumContentSize()
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	FrameworkElement	content = mInternals->mContent.try_as<FrameworkElement>();
	if ((content == nullptr) || ((content.MinWidth() <= 0.0) && (content.MinHeight() <= 0.0)))
		// No minimum
		return *this;

	// Keep the content from getting smaller than its MinWidth / MinHeight - Windows asks at every resize
	//	(WM_GETMINMAXINFO), so the minimum is always worked out at the window's current scale
	Internals::MinimumContentSize*	minimumContentSize =
											new Internals::MinimumContentSize{content.MinWidth(), content.MinHeight()};
	if (!::SetWindowSubclass(mInternals->mHWnd, Internals::minimumContentSizeSubclassProc, 0,
			(DWORD_PTR) minimumContentSize))
		// Not installed
		delete minimumContentSize;

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper& WindowHelper::centerOnScreen()
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	MONITORINFO	monitorInfo{sizeof(MONITORINFO)};
	::GetMonitorInfoW(::MonitorFromWindow(mInternals->mHWnd, MONITOR_DEFAULTTONEAREST), &monitorInfo);

	RECT	windowRect;
	::GetWindowRect(mInternals->mHWnd, &windowRect);

	// Center in the work area
	::SetWindowPos(mInternals->mHWnd, nullptr,
			monitorInfo.rcWork.left +
					((monitorInfo.rcWork.right - monitorInfo.rcWork.left) - (windowRect.right - windowRect.left)) / 2,
			monitorInfo.rcWork.top +
					((monitorInfo.rcWork.bottom - monitorInfo.rcWork.top) - (windowRect.bottom - windowRect.top)) / 2,
			0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

	return *this;
}

//----------------------------------------------------------------------------------------------------------------------
WindowHelper& WindowHelper::closeOwnedWindows()
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	struct Info {
		HWND				mOwnerHWND;
		std::vector<HWND>	mOwnedHWNDs;
	}	info{mInternals->mHWnd, {}};

	// Collect owned windows
	::EnumWindows(
			[](HWND hWnd, LPARAM lParam) -> BOOL{
				// Check owner
				Info&	info = *(Info*) lParam;
				if (::GetWindow(hWnd, GW_OWNER) == info.mOwnerHWND)
					// Owned
					info.mOwnedHWNDs.push_back(hWnd);

				return TRUE;
			},
			(LPARAM) &info);

	// Close each
	for (HWND hWnd : info.mOwnedHWNDs)
		// Close
		::SendMessageW(hWnd, WM_CLOSE, 0, 0);

	return *this;
}
