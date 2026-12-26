//----------------------------------------------------------------------------------------------------------------------
//	ComboBoxHelper.h			©2023 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "ControlHelper.h"

#include "winrt\Windows.Foundation.h"

using ComboBox = winrt::Microsoft::UI::Xaml::Controls::ComboBox;
using DateTime = winrt::Windows::Foundation::DateTime;
using IInspectable = winrt::Windows::Foundation::IInspectable;
using IPropertyValue = winrt::Windows::Foundation::IPropertyValue;
using IStringable = winrt::Windows::Foundation::IStringable;
using Point = winrt::Windows::Foundation::Point;
using PropertyType = winrt::Windows::Foundation::PropertyType;
using Rect = winrt::Windows::Foundation::Rect;
using Size = winrt::Windows::Foundation::Size;
using TimeSpan = winrt::Windows::Foundation::TimeSpan;

//----------------------------------------------------------------------------------------------------------------------
// MARK: ComboBoxHelper

class ComboBoxHelper : public ControlHelper<ComboBox, ComboBoxHelper> {
	// Options
	public:
		enum Options {
			kOptionsNone		= 0,
			kOptionsClearItems	= 1 << 0,
		};

	// Methods
	public:
											// Lifecycle methods
		explicit							ComboBoxHelper(ComboBox comboBox, Options options = kOptionsNone);
											ComboBoxHelper() : ComboBoxHelper(ComboBox()) {}

											// Instance methods
							ComboBoxHelper&	addItem(const winrt::hstring& displayName, const IInspectable& value,
													bool isSelected = false);
							ComboBoxHelper& addItem(const winrt::hstring& displayName, int value,
													bool isSelected = false)
												{ return addItem(displayName, winrt::box_value<int>(value),
														isSelected); }
							ComboBoxHelper& addItem(const winrt::hstring& displayName, std::function<void()> proc,
													bool isSelected = false);
							ComboBoxHelper& addItem(const winrt::hstring& string);
							ComboBoxHelper& addSectionTitleItem(const winrt::hstring& title);
							ComboBoxHelper& addSeparatorItem();

							IInspectable	getSelectedValue() const;
							int				getSelectedIntValue() const;
							winrt::hstring	getText() const;

					const	ComboBoxHelper& selectIndex(uint32_t index) const;
							bool			selectItemWithTag(const winrt::hstring& string) const;
							bool			selectItemWithTag(int value) const;
							bool			selectItemWithTag(
													std::function<bool(const IInspectable& value)> tagValueCompareProc)
													const;
					const	ComboBoxHelper& clearSelection() const;

							ComboBoxHelper& setDropDownOpenedProc(std::function<void()> proc);

							ComboBoxHelper& setEditable(bool editable = true);

							ComboBoxHelper& setItemChosenProc(std::function<void(const IInspectable& value)> proc);

							ComboBoxHelper& setSelectedValueChangedProc(
													std::function<void(const IInspectable& value)> proc);
							ComboBoxHelper& setSelectedIntValueChangedProc(std::function<void(int value)> proc);
							ComboBoxHelper& setSelectionChangedProc(std::function<void()> proc);

							ComboBoxHelper& setText(const winrt::hstring& text, bool addIfNotFound = true);
							ComboBoxHelper& setTextChangedProc(std::function<void(const winrt::hstring& text)> proc);

							ComboBox		getComboBox() const
												{ return getControl(); }

											// Class methods
		static				bool			getIntFromTag(const IInspectable& tag, int& outInt);
};
