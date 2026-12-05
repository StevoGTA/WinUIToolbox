//----------------------------------------------------------------------------------------------------------------------
//	DispatcherQueueHelper.cpp			©2024 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "DispatcherQueueHelper.h"

#include <windows.h>

#include <Microsoft.UI.Dispatching.Interop.h>

using namespace winrt;

//----------------------------------------------------------------------------------------------------------------------
// MARK: DispatcherQueueHelper::Internals

class DispatcherQueueHelper::Internals {
	public:
		Internals(DispatcherQueue dispatcherQueue) : mDispatcherQueue(dispatcherQueue) {}

		DispatcherQueue	mDispatcherQueue;
};

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: DispatcherQueueHelper

// MARK: Lifecycle methods

//----------------------------------------------------------------------------------------------------------------------
DispatcherQueueHelper::DispatcherQueueHelper(DispatcherQueue dispatcherQueue)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	mInternals = new Internals(dispatcherQueue);
}

//----------------------------------------------------------------------------------------------------------------------
DispatcherQueueHelper::~DispatcherQueueHelper()
//----------------------------------------------------------------------------------------------------------------------
{
	delete mInternals;
}

// MARK: Instance methods

//----------------------------------------------------------------------------------------------------------------------
DispatcherQueueHelper& DispatcherQueueHelper::tryEnqueueAfterMilliseconds(std::function<void()> proc,
		long long milliseconds)
//----------------------------------------------------------------------------------------------------------------------
{
	// Queue on detached thread
	DispatcherQueue	dispatcherQueue = mInternals->mDispatcherQueue;
	std::thread([dispatcherQueue, proc, milliseconds]() {
		// Delay
		std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));

		// Call proc on DispatcherQueue
		dispatcherQueue.TryEnqueue([proc](){ proc(); });
	}).detach();

	return *this;
}

// MARK: Class methods

//----------------------------------------------------------------------------------------------------------------------
void DispatcherQueueHelper::runMessageLoopWhile(const std::function<bool()>& shouldContinueProc)
//----------------------------------------------------------------------------------------------------------------------
{
	// Run while should continue
	while (shouldContinueProc()) {
		// Get the next message
		MSG		msg;
		BOOL	result = ::GetMessageW(&msg, nullptr, 0, 0);
		if (result == 0) {
			// Quit
			::PostQuitMessage((int) msg.wParam);
			break;
		} else if (result == -1)
			// Error
			break;
		else if (!::ContentPreTranslateMessage(&msg)) {
			// Dispatch
			::TranslateMessage(&msg);
			::DispatchMessageW(&msg);
		}
	}
}
