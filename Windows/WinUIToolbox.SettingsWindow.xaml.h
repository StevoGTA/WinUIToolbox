//----------------------------------------------------------------------------------------------------------------------
//	WinUIToolbox.SettingsWindow.xaml.h			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "WinUIToolbox.SettingsWindow.g.h"

//----------------------------------------------------------------------------------------------------------------------
// MARK: winrt::WinUIToolbox::implementation

namespace winrt::WinUIToolbox::implementation {

	// MARK: SettingsWindow
	struct SettingsWindow : SettingsWindowT<SettingsWindow> {
		// Classes
		private:
			class	Internals;

		// Methods
		public:
							// Lifecycle methods
							SettingsWindow();
							~SettingsWindow();

							// Class methods
			static	hstring	RegisterPane(const hstring& title, const hstring& glyph,
									const WinUIToolbox::SettingsWindowPaneCreator& paneCreator);
			static	void	SetIconURI(const hstring& iconURI);

			static	void	Show();
			static	void	SelectPane(const hstring& identifier);

		// Properties
		private:
			Internals*	mInternals;
	};
}

//----------------------------------------------------------------------------------------------------------------------
// MARK: - winrt::WinUIToolbox::factory_implementation

namespace winrt::WinUIToolbox::factory_implementation {

	// MARK: SettingsWindow
	struct SettingsWindow : SettingsWindowT<SettingsWindow, implementation::SettingsWindow> {};
}
