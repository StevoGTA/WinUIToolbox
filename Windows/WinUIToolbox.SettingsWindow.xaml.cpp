//----------------------------------------------------------------------------------------------------------------------
//	WinUIToolbox.SettingsWindow.xaml.cpp			©2026 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#include "WinUIToolbox.SettingsWindow.xaml.h"

#include "WindowHelper.h"

#include "winrt\Microsoft.UI.Windowing.h"
#include "winrt\Microsoft.UI.Xaml.Controls.h"
#include "winrt\Microsoft.UI.Xaml.Media.Imaging.h"
#include "winrt\Windows.Foundation.h"
#include "winrt\Windows.Foundation.Collections.h"

#include <algorithm>
#include <map>
#include <vector>

#include "WinUIToolbox.SettingsWindow.g.cpp"

using namespace winrt::WinUIToolbox::implementation;

using BitmapImage = winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage;
using FontIcon = winrt::Microsoft::UI::Xaml::Controls::FontIcon;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using ImageIconSource = winrt::Microsoft::UI::Xaml::Controls::ImageIconSource;
using NavigationView = winrt::Microsoft::UI::Xaml::Controls::NavigationView;
using NavigationViewItem = winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem;
using NavigationViewSelectionChangedEventArgs =
		winrt::Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs;
using OverlappedPresenter = winrt::Microsoft::UI::Windowing::OverlappedPresenter;
using OverlappedPresenterState = winrt::Microsoft::UI::Windowing::OverlappedPresenterState;
using UIElement = winrt::Microsoft::UI::Xaml::UIElement;
using Uri = winrt::Windows::Foundation::Uri;
using Visibility = winrt::Microsoft::UI::Xaml::Visibility;

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - SettingsWindow::Internals

class SettingsWindow::Internals {
	public:
		struct Pane {
			winrt::hstring									mIdentifier;
			winrt::hstring									mTitle;
			winrt::hstring									mGlyph;
			winrt::WinUIToolbox::SettingsWindowPaneCreator	mPaneCreator;
		};

	public:
				Internals(SettingsWindow& settingsWindow) : mSettingsWindow(settingsWindow) {}

		void	addItem(const Pane& pane)
					{
						// Add sidebar item
						FontIcon	fontIcon;
						fontIcon.Glyph(pane.mGlyph);

						NavigationViewItem	navigationViewItem;
						navigationViewItem.Content(winrt::box_value(pane.mTitle));
						navigationViewItem.Icon(fontIcon);
						navigationViewItem.Tag(winrt::box_value(pane.mIdentifier));
						mSettingsWindow.mNavigationView().MenuItems().Append(navigationViewItem);
					}
		void	showPane(const winrt::hstring& identifier)
					{
						// Store
						mCurrentPaneIdentifier = identifier;

						// Find pane
						auto	pane =
										std::find_if(mPanes.begin(), mPanes.end(),
											[&identifier](const Pane& pane)
											{ return pane.mIdentifier == mCurrentPaneIdentifier; });

						// Update window title
						mSettingsWindow.Title(pane->mTitle);
						mSettingsWindow.mTitleBar().Title(pane->mTitle);

						// Create the pane's content the first time it is shown
						if (mContents.find(identifier) == mContents.end()) {
							// Create
							UIElement	content = pane->mPaneCreator();
							mSettingsWindow.mContentGrid().Children().Append(content);
							mContents.emplace(identifier, content);
						}

						// Show only this pane's content
						for (auto& [contentIdentifier, content] : mContents)
							// Update visibility
							content.Visibility(
									(contentIdentifier == identifier) ? Visibility::Visible : Visibility::Collapsed);

						// Select its sidebar item
						for (auto const& menuItem : mSettingsWindow.mNavigationView().MenuItems()) {
							// Check identifier
							if (winrt::unbox_value<winrt::hstring>(menuItem.as<NavigationViewItem>().Tag()) ==
									identifier) {
								// Select (selecting the selected item changes nothing)
								if (mSettingsWindow.mNavigationView().SelectedItem() != menuItem)
									mSettingsWindow.mNavigationView().SelectedItem(menuItem);
								break;
							}
						}
					}

				SettingsWindow&											mSettingsWindow;
				std::map<winrt::hstring, UIElement>						mContents;

		static	std::vector<Pane>										mPanes;
		static	winrt::hstring											mCurrentPaneIdentifier;
		static	winrt::hstring											mIconURI;
		static	winrt::weak_ref<winrt::WinUIToolbox::SettingsWindow>	mOpenSettingsWindow;
};

std::vector<SettingsWindow::Internals::Pane>			SettingsWindow::Internals::mPanes;
winrt::hstring											SettingsWindow::Internals::mCurrentPaneIdentifier;
winrt::hstring											SettingsWindow::Internals::mIconURI;
winrt::weak_ref<winrt::WinUIToolbox::SettingsWindow>	SettingsWindow::Internals::mOpenSettingsWindow;

//----------------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------------
// MARK: - SettingsWindow

// MARK: Lifecycle methods

//----------------------------------------------------------------------------------------------------------------------
SettingsWindow::SettingsWindow()
//----------------------------------------------------------------------------------------------------------------------
{
	// Initialize component
	InitializeComponent();

	// Setup
	mInternals = new Internals(*this);

	// Setup UI
	ExtendsContentIntoTitleBar(true);
	SetTitleBar(mTitleBar());

	if (!Internals::mIconURI.empty()) {
		// Icon
		ImageIconSource	imageIconSource;
		imageIconSource.ImageSource(BitmapImage(Uri(Internals::mIconURI)));
		mTitleBar().IconSource(imageIconSource);
	}

	for (auto const& pane : Internals::mPanes)
		// Add sidebar item
		mInternals->addItem(pane);
	mNavigationView().SelectionChanged(
			[this](const NavigationView& sender,
					const NavigationViewSelectionChangedEventArgs& navigationViewSelectionChangedEventArgs){
				// Show the selected pane
				if (navigationViewSelectionChangedEventArgs.SelectedItem() != nullptr)
					mInternals->showPane(
							winrt::unbox_value<hstring>(
									navigationViewSelectionChangedEventArgs.SelectedItem().as<NavigationViewItem>()
											.Tag()));
			});

	// Show the selected pane - the first until another is selected
	if (!Internals::mPanes.empty())
		// Show
		mInternals->showPane(
				!Internals::mCurrentPaneIdentifier.empty() ?
						Internals::mCurrentPaneIdentifier : Internals::mPanes.front().mIdentifier);
}

//----------------------------------------------------------------------------------------------------------------------
SettingsWindow::~SettingsWindow()
//----------------------------------------------------------------------------------------------------------------------
{
	delete mInternals;
}

// MARK: Class methods

//----------------------------------------------------------------------------------------------------------------------
winrt::hstring SettingsWindow::RegisterPane(const hstring& title, const hstring& glyph,
		const WinUIToolbox::SettingsWindowPaneCreator& paneCreator)
//----------------------------------------------------------------------------------------------------------------------
{
	// Setup
	hstring	identifier = L"SettingsPane" + winrt::to_hstring((uint32_t) Internals::mPanes.size() + 1);

	// Add pane
	Internals::mPanes.push_back(Internals::Pane{identifier, title, glyph, paneCreator});

	// Check if open
	WinUIToolbox::SettingsWindow	settingsWindow = Internals::mOpenSettingsWindow.get();
	if (settingsWindow != nullptr)
		// Add sidebar item
		winrt::get_self<SettingsWindow>(settingsWindow)->mInternals->addItem(Internals::mPanes.back());

	return identifier;
}

//----------------------------------------------------------------------------------------------------------------------
void SettingsWindow::SetIconURI(const hstring& iconURI)
//----------------------------------------------------------------------------------------------------------------------
{
	// Store
	Internals::mIconURI = iconURI;
}

//----------------------------------------------------------------------------------------------------------------------
void SettingsWindow::Show()
//----------------------------------------------------------------------------------------------------------------------
{
	// Check if already open
	WinUIToolbox::SettingsWindow	settingsWindow = Internals::mOpenSettingsWindow.get();
	if (settingsWindow != nullptr) {
		// Bring forward, restoring if minimized
		OverlappedPresenter	overlappedPresenter = settingsWindow.AppWindow().Presenter().try_as<OverlappedPresenter>();
		if ((overlappedPresenter != nullptr) &&
				(overlappedPresenter.State() == OverlappedPresenterState::Minimized))
			// Restore
			overlappedPresenter.Restore();
		settingsWindow.Activate();
	} else {
		// Create and present
		settingsWindow = winrt::make<SettingsWindow>();
		Internals::mOpenSettingsWindow = winrt::make_weak(settingsWindow);
		WindowHelper(settingsWindow)
				.setClosedProc([](){ Internals::mOpenSettingsWindow = nullptr; })
				.present();
	}
}

//----------------------------------------------------------------------------------------------------------------------
void SettingsWindow::SelectPane(const hstring& identifier)
//----------------------------------------------------------------------------------------------------------------------
{
	// Check if open
	WinUIToolbox::SettingsWindow	settingsWindow = Internals::mOpenSettingsWindow.get();
	if (settingsWindow != nullptr)
		// Show
		winrt::get_self<SettingsWindow>(settingsWindow)->mInternals->showPane(identifier);
	else if (std::any_of(Internals::mPanes.begin(), Internals::mPanes.end(),
			[&identifier](const Internals::Pane& pane){ return pane.mIdentifier == identifier; }))
		// Show when next open
		Internals::mCurrentPaneIdentifier = identifier;
}
