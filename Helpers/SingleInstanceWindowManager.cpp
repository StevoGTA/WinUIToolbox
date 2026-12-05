//----------------------------------------------------------------------------------------------------------------------
//	SingleInstanceWindowManager.cpp			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "SingleInstanceWindowManager.h"

#include "DispatcherQueueHelper.h"
#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Windows.Foundation.h"

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

using AppWindow = winrt::Microsoft::UI::Windowing::AppWindow;
using AppWindowChangedEventArgs = winrt::Microsoft::UI::Windowing::AppWindowChangedEventArgs;
using Application = winrt::Microsoft::UI::Xaml::Application;
using DispatcherShutdownMode = winrt::Microsoft::UI::Xaml::DispatcherShutdownMode;
using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using OverlappedPresenter = winrt::Microsoft::UI::Windowing::OverlappedPresenter;
using OverlappedPresenterState = winrt::Microsoft::UI::Windowing::OverlappedPresenterState;
using RoutedEventArgs = winrt::Microsoft::UI::Xaml::RoutedEventArgs;
using SizeInt32 = winrt::Windows::Graphics::SizeInt32;
using WindowEventArgs = winrt::Microsoft::UI::Xaml::WindowEventArgs;

//----------------------------------------------------------------------------------------------------------------------
// MARK: Local data

static	std::map<std::wstring, Window>	sWindows;

//----------------------------------------------------------------------------------------------------------------------
// MARK: - Local proc declarations

static	void	sPresent(Window window);

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - SingleInstanceWindowManager

// MARK: Class methods

//----------------------------------------------------------------------------------------------------------------------
void SingleInstanceWindowManager::showAndWait(Window window)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	Application				application = Application::Current();
	DispatcherShutdownMode	dispatcherShutdownMode = application.DispatcherShutdownMode();
	application.DispatcherShutdownMode(DispatcherShutdownMode::OnExplicitShutdown);

	// Disable this thread's other windows while this one is showing
	std::shared_ptr<std::vector<HWND> >	otherHWNDs = std::make_shared<std::vector<HWND> >();
	::EnumThreadWindows(::GetCurrentThreadId(),
			[](HWND hWnd, LPARAM lParam) -> BOOL {
				// Check if showing and enabled
				if (::IsWindowVisible(hWnd) && ::IsWindowEnabled(hWnd)) {
					// Disable
					::EnableWindow(hWnd, FALSE);
					((std::vector<HWND>*) lParam)->push_back(hWnd);
				}

				return TRUE;
			},
			(LPARAM) otherHWNDs.get());

	AppWindow			appWindow = window.AppWindow();
	winrt::event_token	appWindowChangedToken =
								appWindow.Changed(
										[otherHWNDs](const AppWindow& sender,
												const AppWindowChangedEventArgs& appWindowChangedEventArgs){
											// Check if hidden or shown
											if (appWindowChangedEventArgs.DidVisibilityChange())
												// Enable the other windows while hidden
												for (HWND hWnd : *otherHWNDs)
													// Update
													::EnableWindow(hWnd, !sender.IsVisible());
										});

	std::shared_ptr<bool>	isOpen = std::make_shared<bool>(true);
	window.Closed(
			[isOpen, otherHWNDs](const IInspectable& sender, const WindowEventArgs& windowEventArgs){
				// Enable the other windows again - before this one goes, so one of them becomes active
				for (HWND hWnd : *otherHWNDs)
					// Enable
					::EnableWindow(hWnd, TRUE);

				*isOpen = false;
			});

	// Present
	sPresent(window);

	// Run the message loop until the window closes
	DispatcherQueueHelper::runMessageLoopWhile([isOpen](){ return *isOpen; });

	// Cleanup
	appWindow.Changed(appWindowChangedToken);
	application.DispatcherShutdownMode(dispatcherShutdownMode);
}

//----------------------------------------------------------------------------------------------------------------------
Window SingleInstanceWindowManager::show(std::wstring_view className, const std::function<Window()>& makeProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Check if already open
	std::wstring	key(className);
	auto			iterator = sWindows.find(key);
	if (iterator != sWindows.end()) {
		// Bring forward, restoring if minimized
		Window				window = iterator->second;
		OverlappedPresenter	overlappedPresenter = window.AppWindow().Presenter().try_as<OverlappedPresenter>();
		if ((overlappedPresenter != nullptr) && (overlappedPresenter.State() == OverlappedPresenterState::Minimized))
			// Restore
			overlappedPresenter.Restore();
		window.Activate();

		return window;
	}

	// Create
	Window	window = makeProc();
	sWindows.emplace(key, window);
	window.Closed([key](const IInspectable& sender, const WindowEventArgs& windowEventArgs){ sWindows.erase(key); });

	// Present
	sPresent(window);

	return window;
}

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - Local proc definitions

//----------------------------------------------------------------------------------------------------------------------
void sPresent(Window window)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	OverlappedPresenter	overlappedPresenter = window.AppWindow().Presenter().try_as<OverlappedPresenter>();
	FrameworkElement	content = window.Content().try_as<FrameworkElement>();

	// Size
	if ((content != nullptr) && ((content.MinWidth() > 0.0) || (content.MinHeight() > 0.0)))
		// Open at the minimum size
		WindowHelper(window).sizeToMinimumContentSize();
	else if (content != nullptr) {
		// Size to the content
		WindowHelper(window).sizeToContent();

		std::shared_ptr<winrt::event_token>	loadedToken = std::make_shared<winrt::event_token>();
		*loadedToken =
				content.Loaded(
						[weakWindow = winrt::make_weak(window), loadedToken]
								(const IInspectable& sender, const RoutedEventArgs& routedEventArgs){
									// Once only - the element comes from the sender so the handler doesn't hold it
									sender.as<FrameworkElement>().Loaded(*loadedToken);

									// Size to the content
									Window	loadedWindow = weakWindow.get();
									if (loadedWindow != nullptr)
										// Still around
										WindowHelper(loadedWindow).sizeToContent();
								});

		if (overlappedPresenter != nullptr) {
			// Fixed size
			overlappedPresenter.IsResizable(false);
			overlappedPresenter.IsMaximizable(false);
		}
	}

	// Keep the window from getting smaller than its content's minimum size
	WindowHelper(window).enforceMinimumContentSize();

	// Activate
	window.Activate();
}
