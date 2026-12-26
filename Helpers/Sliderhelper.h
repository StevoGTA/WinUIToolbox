//----------------------------------------------------------------------------------------------------------------------
//	SliderHelper.h			©2024 Stevo Brock		All rights reserved.
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include "ControlHelper.h"

using Slider = winrt::Microsoft::UI::Xaml::Controls::Slider;

//----------------------------------------------------------------------------------------------------------------------
// MARK: SliderHelper

class SliderHelper : public ControlHelper<Slider, SliderHelper> {
	// Methods
	public:
									// Lifecycle methods
		explicit					SliderHelper(Slider slider) : ControlHelper(slider) {}
									SliderHelper() : ControlHelper(Slider()) {}

									// Instance methods
					SliderHelper&	setRange(double minimum, double maximum)
										{ getSlider().Minimum(minimum); getSlider().Maximum(maximum); return *this; }
					SliderHelper&	setStepFrequency(double stepFrequency)
										{ getSlider().StepFrequency(stepFrequency); return *this; }
					SliderHelper&	setThumbToolTipEnabled(bool thumbToolTipEnabled)
										{ getSlider().IsThumbToolTipEnabled(thumbToolTipEnabled); return *this; }

					SliderHelper&	setValue(double value);
					SliderHelper&	setNormalizedValue(double value);

					SliderHelper&	setValueChangedProc(std::function<void(double value)> valueChangedProc);
					SliderHelper&	setNormalizedValueChangedProc(std::function<void(double value)> valueChangedProc);

					Slider			getSlider() const
										{ return getControl(); }
};
