#include "PluginEditor.h"
#include <BinaryData.h>
#include <cmath>

void BassChorusAudioProcessorEditor::VuMeter::setLevelDb (const float newDb)
{
    levelDb = newDb;
    repaint();
}

void BassChorusAudioProcessorEditor::VuMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().reduced (4);
    g.setColour (juce::Colour (0xff0c0c0c));
    g.fillRect (area);
    g.setColour (juce::Colour (0xffe42a2a));
    g.drawRect (area, 1);

    const auto valueArea = area.removeFromBottom (20);
    const auto meterArea = area.reduced (4);

    constexpr int segments = 18;
    const auto segmentGap = 2;
    const auto segmentHeight = juce::jmax (2, (meterArea.getHeight() - (segments - 1) * segmentGap) / segments);
    const auto clampedDb = juce::jlimit (-60.0f, 0.0f, levelDb);
    const auto activeSegments = static_cast<int> (std::round (juce::jmap (clampedDb, -60.0f, 0.0f, 0.0f, static_cast<float> (segments))));

    for (int i = 0; i < segments; ++i)
    {
        const auto y = meterArea.getBottom() - (i + 1) * segmentHeight - i * segmentGap;
        auto seg = juce::Rectangle<int> (meterArea.getX(), y, meterArea.getWidth(), segmentHeight);

        juce::Colour colour (0xff1c1c1c);
        if (i < activeSegments)
        {
            if (i < segments * 0.66f)      colour = juce::Colour (0xff39ff14);
            else if (i < segments * 0.88f) colour = juce::Colour (0xfff4c542);
            else                           colour = juce::Colour (0xffe42a2a);
        }

        g.setColour (colour);
        g.fillRect (seg);
    }

    g.setColour (juce::Colour (0xffe7e3d4));
    g.drawFittedText (juce::String (clampedDb, 1) + " dBFS", valueArea, juce::Justification::centred, 1);
}

void BassChorusAudioProcessorEditor::PunkLookAndFeel::setPunkTypeface (juce::Typeface::Ptr newTypeface)
{
    typeface = std::move (newTypeface);
}

juce::Typeface::Ptr BassChorusAudioProcessorEditor::PunkLookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    juce::ignoreUnused (font);
    if (typeface != nullptr)
        return typeface;

    return juce::LookAndFeel_V4::getTypefaceForFont (font);
}

void BassChorusAudioProcessorEditor::PunkLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                                                         const int x,
                                                                         const int y,
                                                                         const int width,
                                                                         const int height,
                                                                         const float sliderPosProportional,
                                                                         const float rotaryStartAngle,
                                                                         const float rotaryEndAngle,
                                                                         juce::Slider&)
{
    const auto area = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                              static_cast<float> (width), static_cast<float> (height)).reduced (6.0f);
    const auto centre = area.getCentre();
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto bounds = juce::Rectangle<float> (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    const auto angle = juce::jmap (sliderPosProportional, 0.0f, 1.0f, rotaryStartAngle, rotaryEndAngle);

    g.setColour (juce::Colour (0xff1c1c1c));
    g.fillEllipse (bounds);

    g.setColour (juce::Colour (0xffe7e3d4));
    g.drawEllipse (bounds, 2.0f);

    juce::Path pointer;
    pointer.addRectangle (-2.0f, -radius + 6.0f, 4.0f, radius * 0.65f);
    g.setColour (juce::Colour (0xff39ff14));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));

    g.setColour (juce::Colour (0xffe42a2a));
    g.drawEllipse (bounds.expanded (2.0f), 1.0f);
}

void BassChorusAudioProcessorEditor::PunkLookAndFeel::drawLinearSlider (juce::Graphics& g,
                                                                         const int x,
                                                                         const int y,
                                                                         const int width,
                                                                         const int height,
                                                                         const float sliderPos,
                                                                         const float minSliderPos,
                                                                         const float maxSliderPos,
                                                                         const juce::Slider::SliderStyle style,
                                                                         juce::Slider& slider)
{
    juce::ignoreUnused (minSliderPos, maxSliderPos, style, slider);

    const auto track = juce::Rectangle<float> (static_cast<float> (x + width / 2 - 2), static_cast<float> (y), 4.0f, static_cast<float> (height));
    g.setColour (juce::Colour (0xff333333));
    g.fillRect (track);

    g.setColour (juce::Colour (0xffe42a2a));
    g.fillRect (track.withY (sliderPos).withHeight (track.getBottom() - sliderPos));

    g.setColour (juce::Colour (0xff39ff14));
    g.fillRect (static_cast<float> (x), sliderPos - 2.0f, static_cast<float> (width), 4.0f);

    // Draw a subtle "sweet spot" marker at unity gain (0 dB) for trim sliders.
    const auto minValue = static_cast<float> (slider.getMinimum());
    const auto maxValue = static_cast<float> (slider.getMaximum());
    if (minValue < 0.0f && maxValue > 0.0f)
    {
        const auto unityPos = juce::jmap (0.0f, minValue, maxValue, static_cast<float> (y + height), static_cast<float> (y));
        g.setColour (juce::Colour (0xffe7e3d4).withAlpha (0.8f));
        g.drawLine (static_cast<float> (x) + 2.0f, unityPos, static_cast<float> (x + width) - 2.0f, unityPos, 1.0f);
    }
}

BassChorusAudioProcessorEditor::BassChorusAudioProcessorEditor (BassChorusAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    auto typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::PunkFont_ttf,
                                                              BinaryData::PunkFont_ttfSize);
    punkLF.setPunkTypeface (std::move (typeface));
    setLookAndFeel (&punkLF);

    titleLabel.setText ("TRIVIUM RIPPER", juce::dontSendNotification);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    titleLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe7e3d4));
    titleLabel.setFont (juce::Font (32.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    inputMeterLabel.setText ("IN", juce::dontSendNotification);
    inputMeterLabel.setJustificationType (juce::Justification::centred);
    inputMeterLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe7e3d4));
    addAndMakeVisible (inputMeterLabel);
    addAndMakeVisible (inputMeter);

    outputMeterLabel.setText ("OUT", juce::dontSendNotification);
    outputMeterLabel.setJustificationType (juce::Justification::centred);
    outputMeterLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe7e3d4));
    addAndMakeVisible (outputMeterLabel);
    addAndMakeVisible (outputMeter);

    createControls();
    startTimerHz (30);

    setSize (1120, 720);
}

BassChorusAudioProcessorEditor::~BassChorusAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BassChorusAudioProcessorEditor::createControls()
{
    const std::vector<std::pair<juce::String, juce::String>> defs
    {
        { "inputTrim", "IN TRIM" },
        { "lowXO", "LOW XO" },
        { "highXO", "HIGH XO" },
        { "lowCompThreshold", "LOW THR" },
        { "lowCompRatio", "LOW RATIO" },
        { "lowCompAttack", "LOW ATT" },
        { "lowCompRelease", "LOW REL" },
        { "midCompThreshold", "MID THR" },
        { "midCompRatio", "MID RATIO" },
        { "midCompAttack", "MID ATT" },
        { "midCompRelease", "MID REL" },
        { "highCompThreshold", "HIGH THR" },
        { "highCompRatio", "HIGH RATIO" },
        { "highCompAttack", "HIGH ATT" },
        { "highCompRelease", "HIGH REL" },
        { "subLevel", "SUB" },
        { "saturation", "SAT" },
        { "chorusRate", "CH RATE" },
        { "chorusDepth", "CH DEPTH" },
        { "chorusMix", "CH MIX" },
        { "lowGain", "LOW GAIN" },
        { "midGain", "MID GAIN" },
        { "highGain", "HIGH GAIN" },
        { "masterGain", "MASTER" },
        { "outputTrim", "OUT TRIM" }
    };

    controls.reserve (defs.size());

    for (const auto& [id, labelText] : defs)
    {
        auto control = std::make_unique<Control>();
        control->parameterID = id;
        control->displayName = labelText;
        control->slider.setComponentID (id);

        const bool isTrim = (id == "inputTrim" || id == "outputTrim");
        control->slider.setSliderStyle (isTrim ? juce::Slider::LinearVertical : juce::Slider::RotaryVerticalDrag);
        control->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, isTrim ? 76 : 70, 20);
        if (isTrim)
            control->slider.setDoubleClickReturnValue (true, 0.0);
        control->slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe7e3d4));
        control->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff1f1f1f));
        control->slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0f0f0f));

        control->label.setText (labelText, juce::dontSendNotification);
        control->label.setJustificationType (juce::Justification::centred);
        control->label.setColour (juce::Label::textColourId, juce::Colour (0xffe7e3d4));
        control->label.setFont (juce::Font (14.0f, juce::Font::bold));

        control->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.getValueTreeState(), id, control->slider);

        addAndMakeVisible (control->slider);
        addAndMakeVisible (control->label);
        controls.push_back (std::move (control));
    }
}

BassChorusAudioProcessorEditor::Control* BassChorusAudioProcessorEditor::findControl (const juce::String& parameterID) const
{
    for (const auto& control : controls)
    {
        if (control->parameterID == parameterID)
            return control.get();
    }

    return nullptr;
}

void BassChorusAudioProcessorEditor::timerCallback()
{
    inputMeter.setLevelDb (audioProcessor.getInputMeterDb());
    outputMeter.setLevelDb (audioProcessor.getOutputMeterDb());
}

void BassChorusAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff000000));

    g.setColour (juce::Colour (0xffe42a2a));
    g.drawRect (getLocalBounds().reduced (8), 3);

    g.setColour (juce::Colour (0xff39ff14).withAlpha (0.45f));
    const auto midY = getHeight() / 2;
    g.drawLine (12.0f, static_cast<float> (midY - 140), static_cast<float> (getWidth() - 12), static_cast<float> (midY - 136), 2.0f);
    g.drawLine (12.0f, static_cast<float> (midY + 140), static_cast<float> (getWidth() - 12), static_cast<float> (midY + 136), 2.0f);
}

void BassChorusAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);

    titleLabel.setBounds (area.removeFromTop (52));
    area.removeFromTop (8);

    auto leftStrip = area.removeFromLeft (120).reduced (8, 0);
    auto rightStrip = area.removeFromRight (120).reduced (8, 0);
    auto gridArea = area;

    if (auto* inputTrim = findControl ("inputTrim"))
    {
        auto trimArea = leftStrip.removeFromTop (220);
        inputTrim->label.setBounds (trimArea.removeFromTop (20));
        inputTrim->slider.setBounds (trimArea);

        inputMeterLabel.setBounds (leftStrip.removeFromTop (22));
        inputMeter.setBounds (leftStrip.removeFromTop (220));
    }

    if (auto* outputTrim = findControl ("outputTrim"))
    {
        auto trimArea = rightStrip.removeFromTop (220);
        outputTrim->label.setBounds (trimArea.removeFromTop (20));
        outputTrim->slider.setBounds (trimArea);

        outputMeterLabel.setBounds (rightStrip.removeFromTop (22));
        outputMeter.setBounds (rightStrip.removeFromTop (220));
    }

    const std::vector<std::vector<juce::String>> rows
    {
        { "lowXO", "highXO", "subLevel", "saturation" },
        { "lowCompThreshold", "lowCompRatio", "lowCompAttack", "lowCompRelease" },
        { "midCompThreshold", "midCompRatio", "midCompAttack", "midCompRelease" },
        { "highCompThreshold", "highCompRatio", "highCompAttack", "highCompRelease" },
        { "chorusRate", "chorusDepth", "chorusMix" },
        { "lowGain", "midGain", "highGain", "masterGain" }
    };

    const int rowHeight = gridArea.getHeight() / static_cast<int> (rows.size());
    for (size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex)
    {
        const auto& rowIDs = rows[rowIndex];
        auto rowArea = juce::Rectangle<int> (gridArea.getX(),
                                             gridArea.getY() + static_cast<int> (rowIndex) * rowHeight,
                                             gridArea.getWidth(),
                                             rowHeight).reduced (0, 4);

        const int cellWidth = rowArea.getWidth() / static_cast<int> (rowIDs.size());
        const int usedWidth = cellWidth * static_cast<int> (rowIDs.size());
        int x = rowArea.getX() + (rowArea.getWidth() - usedWidth) / 2;

        for (const auto& id : rowIDs)
        {
            if (auto* control = findControl (id))
            {
                auto tile = juce::Rectangle<int> (x, rowArea.getY(), cellWidth, rowArea.getHeight()).reduced (10, 2);
                control->label.setBounds (tile.removeFromTop (20));
                control->slider.setBounds (tile);
            }

            x += cellWidth;
        }
    }
}
