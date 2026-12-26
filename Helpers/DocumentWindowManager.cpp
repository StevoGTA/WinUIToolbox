//----------------------------------------------------------------------------------------------------------------------
//	DocumentWindowManager.cpp			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "DocumentWindowManager.h"

#include "DispatcherQueueHelper.h"
#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Windows.Foundation.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

using AppWindow = winrt::Microsoft::UI::Windowing::AppWindow;
using AppWindowClosingEventArgs = winrt::Microsoft::UI::Windowing::AppWindowClosingEventArgs;
using Application = winrt::Microsoft::UI::Xaml::Application;
using DispatcherShutdownMode = winrt::Microsoft::UI::Xaml::DispatcherShutdownMode;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using WindowEventArgs = winrt::Microsoft::UI::Xaml::WindowEventArgs;

//----------------------------------------------------------------------------------------------------------------------
// MARK: Local data

struct DocumentWindowInfo {
	DocumentWindowInfo(Window window, DocumentWindowManager::CloseRequestProc closeRequestProc) :
		mWindow(window), mCloseRequestProc(closeRequestProc),
				mCloseRequestInProgress(false), mCanClose(false)
		{}

	Window									mWindow;
	DocumentWindowManager::CloseRequestProc	mCloseRequestProc;

	bool									mCloseRequestInProgress;
	bool									mCanClose;
};

static	std::vector<std::shared_ptr<DocumentWindowInfo> >	sDocumentWindowInfos;
static	bool												sIsClosingAll = false;

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - DocumentWindowManager

// MARK: Class methods

//----------------------------------------------------------------------------------------------------------------------
void DocumentWindowManager::add(Window window, CloseRequestProc closeRequestProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	std::shared_ptr<DocumentWindowInfo>	documentWindowInfo =
												std::make_shared<DocumentWindowInfo>(window, closeRequestProc);
	sDocumentWindowInfos.push_back(documentWindowInfo);

	// Setup window
	std::weak_ptr<DocumentWindowInfo>	weakDocumentWindowInfo(documentWindowInfo);

	WindowHelper(window).enforceMinimumContentSize();
	window.AppWindow().Closing(
			[weakDocumentWindowInfo](const AppWindow& sender,
					const AppWindowClosingEventArgs& appWindowClosingEventArgs){
				// Check situation
				std::shared_ptr<DocumentWindowInfo>	closingDocumentWindowInfo = weakDocumentWindowInfo.lock();
				if (closingDocumentWindowInfo == nullptr)
					// No longer around
					return;
				else if (closingDocumentWindowInfo->mCanClose)
					// Already closing
					return;
				else if (closingDocumentWindowInfo->mCloseRequestInProgress)
					// Deny closing
					appWindowClosingEventArgs.Cancel(true);
				else {
					// Check if can close
					closingDocumentWindowInfo->mCloseRequestInProgress = true;
					bool	canClose =
									closingDocumentWindowInfo->mCloseRequestProc(
											[weakDocumentWindowInfo](bool canClose_){
												// Setup
												std::shared_ptr<DocumentWindowInfo>	completedDocumentWindowInfo =
																							weakDocumentWindowInfo
																									.lock();
												if (completedDocumentWindowInfo == nullptr)
													// No longer around
													return;

												// Close request is complete
												completedDocumentWindowInfo->mCloseRequestInProgress = false;

												// Check if can close
												if (canClose_) {
													// Close
													completedDocumentWindowInfo->mCanClose = true;
													completedDocumentWindowInfo->mWindow.Close();
												}
											});
					if (canClose)
						// Closing
						closingDocumentWindowInfo->mCloseRequestInProgress = false;
					else
						// Deny closing - the completion proc closes the window should that be the outcome
						appWindowClosingEventArgs.Cancel(true);
				}
			});
	window.Closed(
			[weakDocumentWindowInfo](const IInspectable& sender, const WindowEventArgs& windowEventArgs){
				// Close the windows presented from this one
				WindowHelper(sender.as<Window>()).closeOwnedWindows();

				// Remove
				sDocumentWindowInfos.erase(
						std::remove(sDocumentWindowInfos.begin(), sDocumentWindowInfos.end(),
								weakDocumentWindowInfo.lock()),
						sDocumentWindowInfos.end());

				// Check if closing all
				if (sIsClosingAll)
					// The caller of closeAll() decides what happens next
					return;

				// Queue the work on the next dispatcher queue tick
				DispatcherQueue::GetForCurrentThread().TryEnqueue([](){
					// Check if we should be exiting
					if (sDocumentWindowInfos.empty() && !sIsClosingAll)
						// Exit
						Application::Current().Exit();
				});
			});
}

//----------------------------------------------------------------------------------------------------------------------
bool DocumentWindowManager::closeAll()
//----------------------------------------------------------------------------------------------------------------------
{
	// Check if already closing all
	if (sIsClosingAll)
		// Already closing all
		return false;
	sIsClosingAll = true;

	// Setup
	Application				application = Application::Current();
	DispatcherShutdownMode	dispatcherShutdownMode = application.DispatcherShutdownMode();
	application.DispatcherShutdownMode(DispatcherShutdownMode::OnExplicitShutdown);

	// Ask each document window
	bool	didCloseAll = true;
	while (didCloseAll && !sDocumentWindowInfos.empty()) {
		// Find the front-most
		std::shared_ptr<DocumentWindowInfo>	documentWindowInfo = sDocumentWindowInfos.front();
		for (HWND hWnd = ::GetTopWindow(nullptr); hWnd != nullptr; hWnd = ::GetNextWindow(hWnd, GW_HWNDNEXT)) {
			// Find info
			auto	iterator =
							std::find_if(sDocumentWindowInfos.begin(), sDocumentWindowInfos.end(),
									[hWnd](const std::shared_ptr<DocumentWindowInfo>& info){
										return WindowHelper(info->mWindow).getWindowHandle() == hWnd;
									});
			if (iterator != sDocumentWindowInfos.end()) {
				// Found
				documentWindowInfo = *iterator;
				break;
			}
		}

		// Bring forward
		documentWindowInfo->mWindow.Activate();

		// Check if a close request is in progress
		if (documentWindowInfo->mCloseRequestInProgress) {
			// Its answer is still to come
			didCloseAll = false;
			break;
		}

		// Ask
		std::shared_ptr<std::optional<bool> >	canClose = std::make_shared<std::optional<bool> >();
		documentWindowInfo->mCloseRequestInProgress = true;
		if (documentWindowInfo->mCloseRequestProc([canClose](bool answer){ *canClose = answer; }))
			// Can close
			*canClose = true;
		else
			// Run the message loop until answered
			DispatcherQueueHelper::runMessageLoopWhile([canClose](){ return !canClose->has_value(); });
		documentWindowInfo->mCloseRequestInProgress = false;

		// Check if can close
		if (canClose->value_or(false)) {
			// Close
			documentWindowInfo->mCanClose = true;
			documentWindowInfo->mWindow.Close();
			sDocumentWindowInfos.erase(
					std::remove(sDocumentWindowInfos.begin(), sDocumentWindowInfos.end(), documentWindowInfo),
					sDocumentWindowInfos.end());
		} else
			// Not all closed
			didCloseAll = false;
	}

	// Cleanup
	application.DispatcherShutdownMode(dispatcherShutdownMode);
	sIsClosingAll = false;

	return didCloseAll;
}
