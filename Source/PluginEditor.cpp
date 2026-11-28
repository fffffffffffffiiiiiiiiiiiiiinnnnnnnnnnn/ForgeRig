#include "PluginEditor.h"

ForgeRigAudioProcessorEditor::ForgeRigAudioProcessorEditor(ForgeRigAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p) {
    setSize(760, 420);

    title.setText("FORGERIG", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(0xffff6b35));
    addAndMakeVisible(title);

    subtitle.setText("GUITAR AMP / EFFECTS WORKSTATION", juce::dontSendNotification);
    subtitle.setFont(juce::Font(juce::FontOptions(11.0f)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(0xffa8adb7));
    addAndMakeVisible(subtitle);

    for (size_t i = 0; i < knobs.size(); ++i) {
        auto& s = knobs[i];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 66, 20);
        s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffff6b35));
        s.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff3a414d));
        s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        addAndMakeVisible(s);

        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setJustificationType(juce::Justification::centred);
        labels[i].setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        labels[i].setColour(juce::Label::textColourId, juce::Colour(0xffd8dce3));
        addAndMakeVisible(labels[i]);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.parameters, ids[i], s);
    }
}

void ForgeRigAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff15191f));
    g.setColour(juce::Colour(0xff202630));
    g.fillRoundedRectangle(18.0f, 82.0f, 724.0f, 310.0f, 12.0f);
    g.setColour(juce::Colour(0xffff6b35));
    g.fillRoundedRectangle(18.0f, 82.0f, 724.0f, 4.0f, 2.0f);
    g.setColour(juce::Colour(0xff353d49));
    g.drawRoundedRectangle(18.0f, 82.0f, 724.0f, 310.0f, 12.0f, 1.0f);

    g.setColour(juce::Colour(0xff7f8793));
    g.setFont(10.0f);
    g.drawText("AMP SECTION", 34, 98, 120, 16, juce::Justification::left);
    g.drawText("STUDIO FX", 34, 260, 120, 16, juce::Justification::left);
}

void ForgeRigAudioProcessorEditor::resized() {
    title.setBounds(28, 18, 300, 42);
    subtitle.setBounds(31, 55, 320, 20);

    const int x0 = 45, width = 134, knobSize = 76;
    for (int i = 0; i < 5; ++i) {
        const int x = x0 + i * width;
        labels[(size_t)i].setBounds(x, 122, 100, 18);
        knobs[(size_t)i].setBounds(x + 12, 140, knobSize, knobSize);
    }
    for (int i = 5; i < 10; ++i) {
        const int x = x0 + (i - 5) * width;
        labels[(size_t)i].setBounds(x, 283, 100, 18);
        knobs[(size_t)i].setBounds(x + 12, 301, knobSize, knobSize);
    }
}
