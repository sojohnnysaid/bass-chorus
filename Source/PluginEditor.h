#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class BassChorusAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit BassChorusAudioProcessorEditor (BassChorusAudioProcessor&);
    ~BassChorusAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class VuMeter final : public juce::Component
    {
    public:
        void setLevelDb (float newDb);
        void paint (juce::Graphics& g) override;

    private:
        float levelDb { -100.0f };
    };

    class PunkLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void setPunkTypeface (juce::Typeface::Ptr newTypeface);
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& font) override;

        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;

        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPos, float minSliderPos, float maxSliderPos,
                               const juce::Slider::SliderStyle, juce::Slider&) override;

    private:
        juce::Typeface::Ptr typeface;
    };

    struct Control
    {
        juce::String parameterID;
        juce::String displayName;
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void createControls();
    Control* findControl (const juce::String& parameterID) const;
    void timerCallback() override;

    BassChorusAudioProcessor& audioProcessor;
    PunkLookAndFeel punkLF;

    juce::Label titleLabel;
    juce::Label inputMeterLabel;
    juce::Label outputMeterLabel;
    VuMeter inputMeter;
    VuMeter outputMeter;
    std::vector<std::unique_ptr<Control>> controls;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassChorusAudioProcessorEditor)
};
