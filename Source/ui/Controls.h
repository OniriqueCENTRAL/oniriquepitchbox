// Onirique PitchBox — the two kinds of control every panel is made of
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "OniriqueSobre.h"
#include "Theme.h"

namespace onirique
{

/** A dial with its name above and its value below. The value can be clicked
    and typed into, for the times a number is known and dragging to it is not
    the quickest way there. */
class Knob final : public Component
{
public:
    explicit Knob (const String& titleToUse) : title (titleToUse)
    {
        slider.setSliderStyle (Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        slider.onValueChange = [this] { updateText(); };
        addAndMakeVisible (slider);

        value.getProperties().set ("pill", true);
        value.setJustificationType (Justification::centred);
        value.setEditable (true);
        value.onEditorShow = [this]
        {
            if (auto* editor = value.getCurrentTextEditor())
                editor->setJustification (Justification::centred);
        };
        value.onTextChange = [this]
        {
            slider.setValue (slider.getValueFromText (value.getText()), sendNotificationSync);
            updateText();
        };
        addAndMakeVisible (value);
    }

    void attach (AudioProcessorValueTreeState& state, const String& parameterId)
    {
        attachment.reset();
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, parameterId, slider);
        updateText();
    }

    void detach() { attachment.reset(); }

    /** Makes the dial speak a parameter's language without following it: the
        dial runs from 0 to 1 as the parameter does, shows the parameter's
        text and reads it back. Whoever calls this moves the parameter. */
    void speak (RangedAudioParameter& parameter, bool bipolar = false)
    {
        attachment.reset();

        slider.setRange (0.0, 1.0);
        slider.textFromValueFunction = [&parameter] (double v) { return parameter.getText ((float) v, 0); };
        slider.valueFromTextFunction = [&parameter] (const String& t) { return (double) parameter.getValueForText (t); };
        slider.setDoubleClickReturnValue (true, parameter.getDefaultValue());

        if (bipolar)
            slider.getProperties().set ("bipolar", true);
        else
            slider.getProperties().remove ("bipolar");
    }

    void updateText()
    {
        value.setText (sobre::sentence (slider.getTextFromValue (slider.getValue())), dontSendNotification);
    }

    void setTitle (const String& text)
    {
        if (title != text)
        {
            title = text;
            repaint();
        }
    }

    /** Written at the two ends of the arc. */
    void setEnds (const String& low, const String& high)
    {
        lowEnd = low;
        highEnd = high;
        repaint();
    }

    void setTicks (int count)   { slider.getProperties().set ("ticks", count); }

    void setAccent (Colour colour)
    {
        slider.getProperties().set ("accent", (int64) colour.getARGB());
        slider.repaint();
    }

    /** The dial's middle and its radius, in the units of the drawing; the
        name and the value find their own places from there. */
    void place (const sobre::Sheet& sheet, float x, float y, float dialRadius, float nameSize = 0.0f)
    {
        radius = dialRadius;
        const auto large = radius > 36.0f;
        namePx = nameSize > 0.0f ? nameSize : (large ? 15.0f : 12.5f);
        valuePx = large ? 16.0f : 12.5f;

        const auto half = jmax (radius * 1.55f, 40.0f) + (lowEnd.isNotEmpty() ? 50.0f : 0.0f);
        const auto top = radius * 1.46f + 12.0f + namePx, bottom = radius * 1.3f + (large ? 20.0f : 16.0f) + 7.0f;
        centre = { half, top };
        sheet.put (*this, x - half, y - top, half * 2.0f, top + bottom);

        const auto dial = Rectangle<float> (3.0f * radius, 3.0f * radius).withCentre (centre);
        slider.setBounds (dial.toNearestInt());
        value.getProperties().set ("px", valuePx);
        value.setBounds (Rectangle<float> (half * 2.0f, valuePx + 8.0f)
                             .withCentre ({ half, top + bottom - 7.0f - valuePx * 0.36f }).toNearestInt());
        value.toFront (false);
    }

    void paint (Graphics& g) override
    {
        sobre::write (g, title, centre.x, centre.y - radius * 1.46f - 10.0f, sobre::text (namePx), sobre::ink);

        if (lowEnd.isNotEmpty())
        {
            sobre::write (g, lowEnd, centre.x - radius * 1.08f, centre.y + radius * 1.11f, sobre::text (13.0f), sobre::dim, Justification::right);
            sobre::write (g, highEnd, centre.x + radius * 1.08f, centre.y + radius * 1.11f, sobre::text (13.0f), sobre::dim, Justification::left);
        }
    }

    Slider slider;
    Label value;

private:
    String title, lowEnd, highEnd;
    Point<float> centre;
    float radius = 20.0f, namePx = 12.5f, valuePx = 12.5f;

    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** A value in a box, dragged up and down, with its name written above it by
    the window: for what is set once and left. */
class ValueField final : public Slider
{
public:
    explicit ValueField (const String& name) : Slider (name)
    {
        setSliderStyle (Slider::RotaryVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (220);
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        sobre::box (g, r, isMouseOverOrDragging());
        g.setColour (sobre::ink);
        g.setFont (sobre::mono (13.0f));
        g.drawText (sobre::sentence (getTextFromValue (getValue())), r, Justification::centred, false);
    }

    void mouseEnter (const MouseEvent& e) override { Slider::mouseEnter (e); repaint(); }
    void mouseExit (const MouseEvent& e) override  { Slider::mouseExit (e); repaint(); }
};

} // namespace onirique
