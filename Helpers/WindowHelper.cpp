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
													//	current scale, grown by the window's own frame at that scale.
													//	Asked at every resize, so it always matches the display.
													UINT	dpi = ::GetDpiForWindow(hWnd);
													double	scale = (double) dpi / (double) USER_DEFAULT_SCREEN_DPI;

													RECT	rect;
													rect.left = 0;
													rect.top = 0;
													rect.right = (LONG) std::ceil(minimumContentSize.mWidth * scale);
													rect.bottom = (LONG) std::ceil(minimumContentSize.mHeight * scale);
													::AdjustWindowRectExForDpi(&rect,
															(DWORD) ::GetWindowLongPtrW(hWnd, GWL_STYLE), FALSE,
															(DWORD) ::GetWindowLongPtrW(hWnd, GWL_EXSTYLE), dpi);

													// Update
													MINMAXINFO*	minMaxInfo = (MINMAXINFO*) lParam;
													minMaxInfo->ptMinTrackSize.x =
															(std::max)(minMaxInfo->ptMinTrackSize.x, rect.right -
																	rect.left);
													minMaxInfo->ptMinTrackSize.y =
															(std::max)(minMaxInfo->ptMinTrackSize.y, rect.bottom -
																	rect.top);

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
	AppWindow::GetFromWindowId(winrt::Microsoft::UI::GetWindowIdFromWindow(mInternals->mHWnd))
			.ResizeClient(
					SizeInt32{(int32_t) std::ceil(desiredSize.Width * scale),
							(int32_t) std::ceil(desiredSize.Height * scale)});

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
	SizeInt32	clientSize = appWindow.ClientSize();

	// Resize - a dimension without a minimum keeps its current size
	appWindow.ResizeClient(
			SizeInt32{
					(content.MinWidth() > 0.0) ? (int32_t) std::ceil(content.MinWidth() * scale) : clientSize.Width,
					(content.MinHeight() > 0.0) ? (int32_t) std::ceil(content.MinHeight() * scale) : clientSize.Height});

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
