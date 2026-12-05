//----------------------------------------------------------------------------------------------------------------------
//	DispatcherQueueHelper.h			©2024 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "winrt\Microsoft.UI.Dispatching.h"

#include <functional>

using DispatcherQueue = winrt::Microsoft::UI::Dispatching::DispatcherQueue;

//----------------------------------------------------------------------------------------------------------------------
// MARK: DispatcherQueueHelper

class DispatcherQueueHelper {
	// Classes
	private:
		class Internals;

	// Methods
	public:
											// Lifecycle methods
		explicit							DispatcherQueueHelper(
													DispatcherQueue dispatcherQueue =
															DispatcherQueue::GetForCurrentThread());
											~DispatcherQueueHelper();

											// Instance methods
					DispatcherQueueHelper&	tryEnqueueAfterMilliseconds(std::function<void()> proc,
													long long milliseconds);

											// Class methods
		static		void					runMessageLoopWhile(const std::function<bool()>& shouldContinueProc);

	// Properties
	private:
		Internals*	mInternals;
};
