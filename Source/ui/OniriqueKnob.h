#pragma once

#include "OniriqueSobre.h"

//==============================================================================
//  Le potard des plugins de Tom : celui de la charte sobre (OniriqueSobre.h). Même appel que la version commune.
//
//      onirique::ui::drawKnob (g, zone, position, angleDebut, angleFin, accent, bipolaire, survolé);
//==============================================================================
namespace onirique::ui
{

inline void drawKnob (juce::Graphics& g, juce::Rectangle<float> area, float position, float startAngle, float endAngle,
                      juce::Colour accent, bool bipolar, bool hover, int ticks = 25)
{
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    if (d >= 8.0f)
        onirique::sobre::knob (g, area.getCentre(), d / 3.0f, position, startAngle, endAngle, accent, bipolar ? 0.5f : 0.0f, hover, ticks);
}

} // namespace onirique::ui
