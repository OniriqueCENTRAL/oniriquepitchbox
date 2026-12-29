#include "NoteGrid.h"

#include "OniriqueSobre.h"

#include <algorithm>

namespace onirique
{

using namespace theme;

namespace
{
    constexpr float kRulerWidth = 64.0f;
    constexpr float kMinSemitonesVisible = 6.0f;
    constexpr float kMaxSemitonesVisible = 60.0f;

    // The whole keyboard, C-1 to C9: as far as the view can be scrolled.
    constexpr float kLowestCents = 0.0f;
    constexpr float kHighestCents = 12000.0f;

    /** Fraction of the view one notch of the wheel moves it by. */
    constexpr float kScrollPerNotch = 0.35f;

    constexpr int kScrollBarSize = 12;
    constexpr float kFootHeight = 56.0f;

    bool isBlackKey (int pitchClass) noexcept   { return pitchClass == 1 || pitchClass == 3 || pitchClass == 6 || pitchClass == 8 || pitchClass == 10; }

    /** What a value tool works on: its range, where a double click puts it
        back, and how much one point of drag moves it. */
    struct Span { float low, high, standard, perPoint; };

    Span spanOf (NoteGrid::Tool tool) noexcept
    {
        switch (tool)
        {
            case NoteGrid::Tool::modulation: return { 0.0f, 2.0f, 1.0f, 0.01f };      // 1 % a point
            case NoteGrid::Tool::correction: return { 0.0f, 1.0f, 1.0f, 0.005f };
            case NoteGrid::Tool::volume:     return { -24.0f, 12.0f, 0.0f, 0.1f };    // dB
            case NoteGrid::Tool::select:
            case NoteGrid::Tool::bypass:     break;
        }

        return { 0.0f, 1.0f, 0.0f, 0.0f };
    }
}

NoteGrid::NoteGrid()
{
    setWantsKeyboardFocus (false);
    setMouseCursor (MouseCursor::NormalCursor);

    for (auto* bar : { &timeBar, &pitchBar })
    {
        bar->setAutoHide (false);
        bar->addListener (this);
        addAndMakeVisible (bar);
    }

    updateScrollBars();
}

void NoteGrid::setAnalysis (pb::Analysis::Ptr newAnalysis)
{
    analysis = std::move (newAnalysis);

    // A different take: the indices no longer mean the same notes.
    selected.clear();
    selectionChanged();

    zoomToFit();
    updateScrollBars();
    repaint();
}

void NoteGrid::setStatus (String newStatus, float newProgress)
{
    status = std::move (newStatus);
    progress = newProgress;
    repaint();
}

void NoteGrid::setFoot (const String& left, const String& right)
{
    if (left == footLeft && right == footRight)
        return;

    footLeft = left;
    footRight = right;
    resized();
}

float NoteGrid::plotHeight() const   { return jmax (1.0f, (float) getHeight() - kFootHeight); }

float NoteGrid::noteHeight() const
{
    const auto rowHeight = plotHeight() / jmax (1.0f, (viewHighCents - viewLowCents) / 100.0f);
    return jlimit (5.0f, 42.0f, rowHeight * 0.77f);
}

void NoteGrid::updateScrollBars()
{
    const auto total = (double) jmax ((int64_t) 1, analysis != nullptr ? analysis->numSamples : viewLength);

    timeBar.setRangeLimits (0.0, total, dontSendNotification);
    timeBar.setCurrentRange ((double) viewStart, (double) jmin ((int64_t) total, viewLength), dontSendNotification);

    // The bar runs downwards and pitch runs upwards, so it holds the distance
    // from the top of the keyboard rather than the pitch itself.
    pitchBar.setRangeLimits (0.0, (double) (kHighestCents - kLowestCents), dontSendNotification);
    pitchBar.setCurrentRange ((double) (kHighestCents - viewHighCents),
                              (double) (viewHighCents - viewLowCents), dontSendNotification);
}

void NoteGrid::scrollBarMoved (ScrollBar* bar, double newRangeStart)
{
    if (bar == &timeBar)
    {
        viewStart = (int64_t) newRangeStart;
    }
    else
    {
        const auto span = viewHighCents - viewLowCents;
        viewHighCents = kHighestCents - (float) newRangeStart;
        viewLowCents = viewHighCents - span;
    }

    repaint();
}

void NoteGrid::setPlayhead (int64_t sample, bool visible, bool playing)
{
    visible = visible && analysis != nullptr && sample >= 0 && sample <= analysis->numSamples;

    if (visible == playheadVisible && (! visible || sample == playhead))
        return;

    const auto strip = [this] (int64_t at)
    {
        return Rectangle<int> (roundToInt (timeToX (at)) - 8, 0, 16, getHeight());
    };

    if (playheadVisible)
        repaint (strip (playhead));

    playhead = sample;
    playheadVisible = visible;

    if (! visible)
        return;

    // Turn the page when the line runs off it, unless the user has hold of
    // something: the grid must not move under a drag.
    const auto outside = sample < viewStart || sample >= viewStart + viewLength;

    if (playing && outside && draggingNote < 0 && ! lassoing)
    {
        viewStart = jlimit ((int64_t) 0, jmax ((int64_t) 0, analysis->numSamples - viewLength),
                            sample - viewLength / 20);
        updateScrollBars();
        repaint();
        return;
    }

    repaint (strip (playhead));
}

void NoteGrid::zoomToFit()
{
    if (analysis == nullptr || analysis->notes.empty())
    {
        viewStart = 0;
        viewLength = jmax ((int64_t) 1, analysis != nullptr ? analysis->numSamples : (int64_t) 1);
        return;
    }

    viewStart = 0;
    viewLength = jmax ((int64_t) 1, analysis->numSamples);

    // Fit the sung range with a couple of semitones of air above and below, so
    // a note dragged to the edge still has somewhere to go.
    float lo = 1.0e9f, hi = -1.0e9f;

    for (const auto& n : analysis->notes)
    {
        lo = jmin (lo, n.centsDetected);
        hi = jmax (hi, n.centsDetected);
    }

    if (hi < lo)
    {
        lo = 4800.0f;
        hi = 7200.0f;
    }

    const auto centre = (lo + hi) * 0.5f;
    const auto span = jmax (hi - lo + 600.0f, kMinSemitonesVisible * 100.0f);

    viewLowCents  = centre - span * 0.5f;
    viewHighCents = centre + span * 0.5f;
}

//==============================================================================
float NoteGrid::timeToX (int64_t sample) const
{
    const auto w = (float) getWidth() - kRulerWidth;
    return kRulerWidth + w * (float) ((double) (sample - viewStart) / (double) viewLength);
}

int64_t NoteGrid::xToTime (float x) const
{
    const auto w = jmax (1.0f, (float) getWidth() - kRulerWidth);
    return viewStart + (int64_t) ((double) ((x - kRulerWidth) / w) * (double) viewLength);
}

float NoteGrid::centsToY (float cents) const
{
    const auto h = plotHeight();
    return h * (viewHighCents - cents) / jmax (1.0f, viewHighCents - viewLowCents);
}

float NoteGrid::yToCents (float y) const
{
    const auto h = jmax (1.0f, plotHeight());
    return viewHighCents - (y / h) * (viewHighCents - viewLowCents);
}

//==============================================================================
void NoteGrid::paint (Graphics& g)
{
    const auto plot = getLocalBounds().toFloat().withHeight (plotHeight());

    g.setColour (sobre::ground);
    g.fillRect (plot);

    drawFoot (g);

    {
        const Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.toNearestInt());

        drawGrid (g);
        drawKeyboard (g);
    }

    if (analysis == nullptr)
    {
        g.setColour (haze);
        g.setFont (sobre::text (14.0f));
        g.drawFittedText (status.isNotEmpty() ? status : "No take loaded",
                          plot.withTrimmedLeft (kRulerWidth).reduced (30.0f, 0.0f).toNearestInt(), Justification::centred, 3, 1.0f);
        return;
    }

    // Everything that belongs to the take is clipped to the right of the
    // keyboard: scrolled or zoomed, a note slides under it, not over it.
    {
        const Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.withTrimmedLeft (kRulerWidth).toNearestInt());

        drawNotes (g);
        drawPitchCurve (g);
        drawToolReadout (g);

        if (playheadVisible && playhead >= viewStart && playhead <= viewStart + viewLength)
        {
            g.setColour (Colours::white);
            g.fillRect (timeToX (playhead) - 0.65f, 0.0f, 1.3f, plot.getHeight());
        }

        if (lassoing)
        {
            const Rectangle<float> box (lassoStart, lassoEnd);

            g.setColour (sobre::accent().withAlpha (0.12f));
            g.fillRect (box);
            g.setColour (sobre::accent().withAlpha (0.8f));
            g.drawRect (box, 1.0f);
        }
    }

    if (progress > 0.0f && progress < 1.0f)
    {
        // Analysing. Say so over the top rather than showing an empty grid.
        const auto bar = plot.withTrimmedLeft (kRulerWidth).removeFromBottom (44.0f).reduced (14.0f, 10.0f);

        sobre::box (g, bar);
        g.setColour (sobre::lit());
        g.fillRoundedRectangle (bar.reduced (1.0f).withWidth (jmax (12.0f, (bar.getWidth() - 2.0f) * progress)), 7.0f);

        g.setColour (mist);
        g.setFont (sobre::text (12.0f));
        g.drawText (status, bar, Justification::centred, false);
    }
}

void NoteGrid::drawFoot (Graphics& g)
{
    const auto foot = getLocalBounds().toFloat().withTop (plotHeight());

    g.setColour (Colour (0xff121012));
    g.fillRect (foot);
    sobre::hline (g, foot.getX(), foot.getRight(), foot.getY() + 0.5f);

    // The texts keep clear of the scroll bar between them.
    g.setColour (sobre::dim);
    g.setFont (sobre::mono (12.0f));
    g.drawText (footLeft, foot.withTrimmedLeft (14.0f).withRight ((float) timeBar.getX() - 12.0f), Justification::centredLeft, true);
    g.drawText (footRight, foot.withLeft ((float) timeBar.getRight() + 12.0f).withTrimmedRight (16.0f), Justification::centredRight, true);
}

void NoteGrid::drawGrid (Graphics& g)
{
    const auto h = plotHeight();
    const auto w = (float) getWidth();

    const auto lowMidi  = (int) std::floor (viewLowCents / 100.0f);
    const auto highMidi = (int) std::ceil (viewHighCents / 100.0f);

    std::array<bool, 12> allowed {};
    allowed.fill (true);

    if (edits != nullptr)
        allowed = edits->settings.scale.pitchClasses();

    // Rows that belong to the scale are lifted out of the background, so where
    // a note is allowed to land is readable at a glance; with every note
    // allowed, it is the white keys that are.
    const auto chromatic = std::all_of (allowed.begin(), allowed.end(), [] (bool b) { return b; });
    const auto rowHeight = h / jmax (1.0f, (viewHighCents - viewLowCents) / 100.0f);

    for (int midi = lowMidi; midi <= highMidi; ++midi)
    {
        const auto y = centsToY ((float) midi * 100.0f) - rowHeight * 0.5f;
        const auto pc = ((midi % 12) + 12) % 12;

        g.setColour (Colour ((chromatic ? ! isBlackKey (pc) : allowed[(size_t) pc]) ? 0xff1a171a : 0xff100e10));
        g.fillRect (kRulerWidth, y, w - kRulerWidth, rowHeight + 0.5f);
        sobre::hline (g, kRulerWidth, w, y, Colour (0xff262225));
    }

    // The time in the take, a line at every round step of it.
    if (analysis == nullptr || analysis->sampleRate <= 0.0)
        return;

    const auto seconds = (double) viewLength / analysis->sampleRate;
    double step = 0.05;

    for (const auto candidate : { 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 30.0, 60.0, 120.0, 300.0 })
        if (step * (double) (w - kRulerWidth) / jmax (1.0e-6, seconds) < 100.0)
            step = candidate;

    const auto first = (int64_t) std::ceil ((double) viewStart / analysis->sampleRate / step);

    for (auto i = first;; ++i)
    {
        const auto t = (double) i * step;
        const auto x = timeToX ((int64_t) (t * analysis->sampleRate));

        if (x > w)
            break;

        sobre::vline (g, x, 0.0f, h, Colour (0xff2b272b));

        const auto minutes = (int) (t / 60.0);
        const auto rest = t - 60.0 * minutes;
        const auto label = String (minutes) + ":" + (step < 1.0 ? String (rest, 2).paddedLeft ('0', 5) : String (roundToInt (rest)).paddedLeft ('0', 2));
        sobre::write (g, label, x + 6.0f, 15.0f, sobre::mono (11.0f), sobre::dim, Justification::left);
    }
}

void NoteGrid::drawKeyboard (Graphics& g)
{
    const auto h = plotHeight();
    const auto rowHeight = h / jmax (1.0f, (viewHighCents - viewLowCents) / 100.0f);
    const auto labelled = rowHeight > 11.0f;
    const auto font = sobre::text (jmin (12.0f, rowHeight * 0.72f));
    const Colour seam (0xff8d8587);

    std::array<bool, 12> allowed {};
    allowed.fill (true);

    if (edits != nullptr)
        allowed = edits->settings.scale.pitchClasses();

    g.setColour (Colour (0xffd8d1d1));
    g.fillRect (0.0f, 0.0f, kRulerWidth, h);

    for (int midi = (int) std::floor (viewLowCents / 100.0f); midi <= (int) std::ceil (viewHighCents / 100.0f); ++midi)
    {
        const auto y = centsToY ((float) midi * 100.0f);
        const auto pc = ((midi % 12) + 12) % 12;
        const auto name = String (pb::noteName (pc)) + String (midi / 12 - 1);
        const auto inScale = allowed[(size_t) pc];

        if (isBlackKey (pc))
        {
            const auto inset = jmin (3.0f, rowHeight * 0.08f);

            sobre::hline (g, 0.0f, kRulerWidth, y, seam);
            g.setColour (Colour (0xff1a1719));
            g.fillRoundedRectangle (-3.0f, y - rowHeight * 0.5f + inset, 43.0f, rowHeight - 2.0f * inset, 3.0f);

            if (labelled)
                sobre::write (g, name, 20.0f, y + font.getHeight() * 0.3f, font, inScale ? Colour (0xffe6dfe0) : Colour (0xff7d7577));
        }
        else
        {
            // Two white keys side by side, E and F or B and C.
            if (pc == 4 || pc == 11)
                sobre::hline (g, 0.0f, kRulerWidth, y - rowHeight * 0.5f, seam);

            if (labelled)
                sobre::write (g, name, kRulerWidth - 6.0f, y + font.getHeight() * 0.3f, font, inScale ? Colour (0xff1a1719) : Colour (0xff8a8284),
                              Justification::right);
        }
    }
}

void NoteGrid::drawPitchCurve (Graphics& g)
{
    const auto& track = analysis->track;

    if (track.empty())
        return;

    Path sung, corrected;
    bool sungOpen = false, correctedOpen = false;

    const auto haveEdits = edits != nullptr && ! edits->notes.empty();

    // Only what is on screen and inside what is being repainted. A whole song
    // is tens of thousands of frames, and the playhead alone asks for a narrow
    // strip of the grid to be redrawn thirty times a second; walking every
    // frame for that would tie up the host's interface as well as ours.
    const auto clip = g.getClipBounds();
    const auto from = jmax (viewStart, xToTime ((float) clip.getX() - 6.0f));
    const auto to = jmin (viewStart + viewLength, xToTime ((float) clip.getRight() + 6.0f));

    const auto& frames = track.frames;
    const auto hop = (int64_t) jmax (1, track.hopSize);

    auto first = std::lower_bound (frames.begin(), frames.end(), from - 2 * hop,
                                   [] (const pb::PitchFrame& f, int64_t sample) { return f.sampleIndex < sample; });
    auto last = std::upper_bound (frames.begin(), frames.end(), to + 2 * hop,
                                  [] (int64_t sample, const pb::PitchFrame& f) { return sample < f.sampleIndex; });

    // And no more than a couple of points to the pixel: beyond that they only
    // draw over one another.
    const auto pixels = jmax (1.0f, (float) getWidth() - kRulerWidth);
    const auto framesPerPixel = ((double) viewLength / (double) hop) / (double) pixels;
    const auto stride = (std::ptrdiff_t) jmax (1.0, std::floor (framesPerPixel / 2.0));

    for (auto it = first; it < last; it += jmin (stride, last - it))
    {
        const auto& frame = *it;

        if (! frame.voiced || frame.f0Hz <= 0.0f)
        {
            sungOpen = false;
            correctedOpen = false;
            continue;
        }

        const auto cents = (float) pb::hzToCents (frame.f0Hz);
        const auto x = timeToX (frame.sampleIndex);
        const auto y = centsToY (cents);

        if (! sungOpen) { sung.startNewSubPath (x, y); sungOpen = true; }
        else            { sung.lineTo (x, y); }

        if (! haveEdits)
            continue;

        // Where that frame will end up once the correction is applied. Drawing
        // both curves is what lets someone judge a setting without listening
        // to the whole phrase first.
        const auto idx = pb::noteAtSample (edits->notes, frame.sampleIndex);

        if (idx < 0)
        {
            correctedOpen = false;
            continue;
        }

        const auto& n = edits->notes[(size_t) idx];
        const auto residual = cents - n.centsDetected;
        const auto shift = n.bypassed ? 0.0f : n.correctAmount * (n.targetCents - n.centsDetected);
        const auto vib = n.bypassed ? residual : n.vibratoScale * residual;
        const auto outCents = n.centsDetected + shift + vib;
        const auto cy = centsToY (outCents);

        if (! correctedOpen) { corrected.startNewSubPath (x, cy); correctedOpen = true; }
        else                 { corrected.lineTo (x, cy); }
    }

    g.setColour (Colour (0x80a89fa1));
    g.strokePath (sung, PathStrokeType (1.2f));

    g.setColour (Colours::white.withAlpha (0.9f));
    g.strokePath (corrected, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));
}

/** The outline of the take inside a note: where it is loud and where it dies. */
void NoteGrid::drawOutline (Graphics& g, const pb::Note& n, Rectangle<float> blob, Colour colour)
{
    const auto& envelope = analysis->envelope;
    constexpr auto hop = (int64_t) pb::Analysis::kEnvelopeHop;
    const auto first = jlimit ((int64_t) 0, (int64_t) envelope.size(), n.startSample / hop);
    const auto last = jlimit (first, (int64_t) envelope.size(), n.endSample / hop + 1);

    if (last - first < 2 || blob.getWidth() < 6.0f)
        return;

    const auto loudest = *std::max_element (envelope.begin() + first, envelope.begin() + last);

    if (loudest < 1.0e-5f)
        return;

    // A point every two pixels of what shows, each the loudest of its stretch.
    const auto left = jmax (blob.getX(), kRulerWidth - 4.0f), right = jmin (blob.getRight(), (float) getWidth() + 4.0f);
    const auto points = jmax (2, (int) ((right - left) * 0.5f));
    const auto middle = blob.getCentreY(), reach = blob.getHeight() * 0.42f;
    std::vector<Point<float>> top;
    top.reserve ((size_t) points + 1);

    for (int i = 0; i <= points; ++i)
    {
        const auto x = left + (right - left) * (float) i / (float) points;
        const auto from = jlimit (first, last - 1, xToTime (x - 1.5f) / hop);
        const auto to = jlimit (from + 1, last, xToTime (x + 1.5f) / hop + 1);
        const auto level = *std::max_element (envelope.begin() + from, envelope.begin() + to) / loudest;
        top.push_back ({ x, reach * level });
    }

    Path outline;
    outline.startNewSubPath (top.front().x, middle - top.front().y);

    for (const auto& p : top)
        outline.lineTo (p.x, middle - p.y);

    for (auto p = top.rbegin(); p != top.rend(); ++p)
        outline.lineTo (p->x, middle + p->y);

    outline.closeSubPath();
    g.setColour (colour);
    g.fillPath (outline);
}

void NoteGrid::drawNotes (Graphics& g)
{
    if (edits == nullptr)
        return;

    for (size_t i = 0; i < edits->notes.size(); ++i)
    {
        const auto& n = edits->notes[i];
        const auto blob = blobFor (i);

        if (blob.getRight() < kRulerWidth || blob.getX() > (float) getWidth())
            continue;

        // Nor anything outside the part being repainted.
        if (blob.getRight() < (float) g.getClipBounds().getX() - 8.0f || blob.getX() > (float) g.getClipBounds().getRight() + 8.0f)
            continue;

        const auto resting = centsToY (n.centsDetected);
        const auto corner = jmin (5.0f, blob.getHeight() * 0.3f);

        // A ghost where the note was actually sung, when correction moved it.
        if (std::abs (blob.getCentreY() - resting) > 1.0f)
        {
            g.setColour (Colour (0x55a89fa1));
            g.drawRoundedRectangle (blob.withCentre ({ blob.getCentreX(), resting }), corner, 1.0f);
        }

        const auto touched = i < edits->touched.size() && edits->touched[i];
        const auto picked = isSelected (i);
        const auto hovered = (int) i == hoveredNote || (int) i == draggingNote;

        // Left alone, a note is grey; chosen, it is lit.
        const auto body = picked ? sobre::lit() : n.bypassed ? Colour (0xff242124) : onirique::look::tint (0xff3a0f18);
        const auto edge = picked ? sobre::accent() : n.bypassed ? sobre::idle : sobre::accent().withAlpha (0.7f);
        const auto wave = n.bypassed ? Colour (picked ? 0xffb9b1b3 : 0xff6f676a) : picked ? sobre::accent() : onirique::look::tint (0xffb43446);

        g.setColour (hovered ? body.brighter (0.12f) : body);
        g.fillRoundedRectangle (blob, corner);

        if (analysis != nullptr)
        {
            const Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (blob.getSmallestIntegerContainer());
            drawOutline (g, n, blob, wave);
        }

        g.setColour (hovered ? edge.withAlpha (1.0f).brighter (0.2f) : edge);
        g.drawRoundedRectangle (blob.reduced (0.5f), corner, picked ? 1.4f : 1.0f);

        // A note edited by hand carries a small dot.
        if (touched && ! n.bypassed && blob.getWidth() > 14.0f && blob.getHeight() > 11.0f)
        {
            g.setColour (Colours::white);
            g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre ({ blob.getRight() - 6.0f, blob.getY() + 6.0f }));
        }
    }
}

//==============================================================================
int NoteGrid::noteAt (Point<float> p) const
{
    if (edits == nullptr)
        return -1;

    for (size_t i = 0; i < edits->notes.size(); ++i)
        if (blobFor (i).expanded (0.0f, 3.0f).contains (p))
            return (int) i;

    return -1;
}

Rectangle<float> NoteGrid::blobFor (size_t index) const
{
    const auto& n = edits->notes[index];
    const auto tall = noteHeight();

    return { timeToX (n.startSample),
             centsToY (n.resultCents()) - tall * 0.5f,
             jmax (3.0f, timeToX (n.endSample) - timeToX (n.startSample)),
             tall };
}

//==============================================================================
bool NoteGrid::isSelected (size_t index) const
{
    return index < selected.size() && selected[index] != 0;
}

void NoteGrid::fitSelectionToNotes()
{
    selected.resize (edits != nullptr ? edits->notes.size() : (size_t) 0, 0);
}

void NoteGrid::selectionChanged()
{
    if (onSelectionChanged)
        onSelectionChanged();
}

std::vector<int> NoteGrid::getSelection() const
{
    std::vector<int> result;

    if (edits == nullptr)
        return result;

    for (size_t i = 0; i < edits->notes.size(); ++i)
        if (isSelected (i))
            result.push_back ((int) i);

    return result;
}

void NoteGrid::mouseMove (const MouseEvent& e)
{
    const auto was = hoveredNote;
    hoveredNote = noteAt (e.position);

    if (was != hoveredNote)
    {
        setMouseCursor (hoveredNote < 0           ? MouseCursor::NormalCursor
                        : tool == Tool::bypass   ? MouseCursor::PointingHandCursor
                                                 : MouseCursor::UpDownResizeCursor);
        repaint();
    }
}

void NoteGrid::mouseDown (const MouseEvent& e)
{
    draggingNote = -1;
    lassoing = false;
    panning = false;

    if (e.mods.isMiddleButtonDown() || e.mods.isRightButtonDown())
    {
        panning = true;
        panStart = e.position;
        panStartTime = viewStart;
        panStartLowCents = viewLowCents;
        setMouseCursor (MouseCursor::DraggingHandCursor);
        return;
    }

    if (edits == nullptr)
        return;

    fitSelectionToNotes();

    const auto hit = noteAt (e.position);
    const auto adding = e.mods.isCtrlDown() || e.mods.isShiftDown() || e.mods.isCommandDown();

    if (hit < 0)
    {
        // Empty grid: start a box, the way a desktop does.
        if (! adding)
            std::fill (selected.begin(), selected.end(), (char) 0);

        lassoing = true;
        lassoStart = lassoEnd = e.position;
        lassoBase = selected;

        selectionChanged();
        repaint();
        return;
    }

    if (adding)
    {
        selected[(size_t) hit] = selected[(size_t) hit] != 0 ? (char) 0 : (char) 1;
        selectionChanged();
        repaint();

        if (selected[(size_t) hit] == 0)
            return;
    }
    else if (selected[(size_t) hit] == 0)
    {
        std::fill (selected.begin(), selected.end(), (char) 0);
        selected[(size_t) hit] = 1;
        selectionChanged();
    }

    if (tool == Tool::bypass)
    {
        toggleBypass (hit);
        return;
    }

    draggingNote = hit;
    dragChanged = false;
    dragStartCents = yToCents (e.position.y);
    dragStartY = e.position.y;

    dragStartValues.resize (edits->notes.size());

    for (size_t i = 0; i < edits->notes.size(); ++i)
        dragStartValues[i] = valueOf (edits->notes[i]);

    dragStartTargets.resize (edits->notes.size());
    dragWasTouched.resize (edits->notes.size());

    for (size_t i = 0; i < edits->notes.size(); ++i)
    {
        dragStartTargets[i] = edits->notes[i].targetCents;
        dragWasTouched[i] = i < edits->touched.size() && edits->touched[i];
    }

    if (onAudition)
        onAudition (hit, xToTime (e.position.x));

    repaint();
}

void NoteGrid::mouseDrag (const MouseEvent& e)
{
    if (panning)
    {
        // The grid follows the hand: what was under the pointer stays there.
        const auto width = jmax (1.0f, (float) getWidth() - kRulerWidth);
        const auto span = viewHighCents - viewLowCents;
        const auto total = analysis != nullptr ? analysis->numSamples : viewLength;

        viewStart = jlimit ((int64_t) 0, jmax ((int64_t) 0, total - viewLength),
                            panStartTime - (int64_t) ((double) ((e.position.x - panStart.x) / width)
                                                      * (double) viewLength));

        viewLowCents = jlimit (kLowestCents, jmax (kLowestCents, kHighestCents - span),
                               panStartLowCents + (e.position.y - panStart.y) / jmax (1.0f, plotHeight()) * span);
        viewHighCents = viewLowCents + span;

        updateScrollBars();
        repaint();
        return;
    }

    if (edits == nullptr)
        return;

    if (lassoing)
    {
        lassoEnd = e.position;
        const Rectangle<float> box (lassoStart, lassoEnd);

        fitSelectionToNotes();

        for (size_t i = 0; i < selected.size(); ++i)
        {
            const auto inBase = i < lassoBase.size() && lassoBase[i] != 0;
            selected[i] = (inBase || box.intersects (blobFor (i))) ? (char) 1 : (char) 0;
        }

        selectionChanged();
        repaint();
        return;
    }

    if (draggingNote < 0 || (size_t) draggingNote >= dragStartTargets.size()
        || edits->notes.size() != dragStartTargets.size())
        return;

    const auto grabbed = (size_t) draggingNote;

    if (isValueTool())
    {
        if (dragStartValues.size() != edits->notes.size())
            return;

        // Up is more. Every note the drag moves gets the same change, so
        // notes set apart keep their difference.
        const auto span = spanOf (tool);
        const auto change = (dragStartY - e.position.y) * span.perPoint * (e.mods.isShiftDown() ? 0.2f : 1.0f);

        if (! dragChanged)
        {
            if (std::abs (dragStartY - e.position.y) < 2.0f)
                return;

            dragChanged = true;

            if (onBeginEdit)
                onBeginEdit();
        }

        edits->touched.resize (edits->notes.size(), false);

        for (size_t i = 0; i < edits->notes.size(); ++i)
        {
            if (i != grabbed && ! isSelected (i))
                continue;

            setValueOf (edits->notes[i], jlimit (span.low, span.high, dragStartValues[i] + change));
            edits->touched[i] = true;
        }

        edits->bump();

        if (onEdit)
            onEdit();

        repaint();
        return;
    }

    const auto delta = yToCents (e.position.y) - dragStartCents;
    auto target = dragStartTargets[grabbed] + delta;

    // Free drag with a modifier, otherwise land on the scale. Dragging a note
    // by hand should put it exactly where the user means it, and most of the
    // time that is a scale tone.
    if (! e.mods.isAltDown())
        target = edits->settings.scale.snapCents (target);

    // Every selected note moves by what the grabbed one moved, so a phrase
    // keeps its shape when it is shifted as a whole.
    const auto shift = target - dragStartTargets[grabbed];

    if (! dragChanged)
    {
        if (approximatelyEqual (shift, 0.0f))
            return;   // a click, not a drag: nothing to undo yet

        dragChanged = true;

        if (onBeginEdit)
            onBeginEdit();
    }

    edits->touched.resize (edits->notes.size(), false);

    for (size_t i = 0; i < edits->notes.size(); ++i)
    {
        if (i != grabbed && ! isSelected (i))
            continue;

        edits->notes[i].targetCents = dragStartTargets[i] + shift;

        // Grabbing a note means you want it moved, so give it full correction
        // unless the user had already dialled it back.
        if (! dragWasTouched[i])
            edits->notes[i].correctAmount = 1.0f;

        edits->touched[i] = true;
    }

    edits->bump();

    if (onEdit)
        onEdit();

    repaint();
}

void NoteGrid::mouseUp (const MouseEvent& e)
{
    // A box that never opened was a click: it says where to play from.
    if (lassoing && e.getDistanceFromDragStart() < 4 && analysis != nullptr && onLocate)
        onLocate (jlimit ((int64_t) 0, analysis->numSamples, xToTime (e.position.x)));

    if (draggingNote >= 0 && onAudition)
        onAudition (-1, 0);

    if (panning)
        setMouseCursor (MouseCursor::NormalCursor);

    draggingNote = -1;
    lassoing = false;
    panning = false;
    repaint();
}

void NoteGrid::mouseDoubleClick (const MouseEvent& e)
{
    const auto index = noteAt (e.position);

    if (index < 0 || edits == nullptr)
        return;

    // Double click takes a note out of the correction entirely: the usual
    // reason a corrector sounds wrong is one deliberate bend it should not
    // have touched. The bypass tool does it on a single click already.
    if (tool == Tool::select)
    {
        toggleBypass (index);
        return;
    }

    if (! isValueTool())
        return;

    // With a value tool it puts the value back where it started.
    if (onBeginEdit)
        onBeginEdit();

    edits->touched.resize (edits->notes.size(), false);

    for (size_t i = 0; i < edits->notes.size(); ++i)
    {
        if ((int) i != index && ! (isSelected ((size_t) index) && isSelected (i)))
            continue;

        setValueOf (edits->notes[i], spanOf (tool).standard);
        edits->touched[i] = true;
    }

    edits->bump();

    if (onEdit)
        onEdit();

    repaint();
}

void NoteGrid::toggleBypass (int index)
{
    if (index < 0 || edits == nullptr || (size_t) index >= edits->notes.size())
        return;

    if (onBeginEdit)
        onBeginEdit();

    // With several selected, they all follow the one clicked.
    const auto bypass = ! edits->notes[(size_t) index].bypassed;

    edits->touched.resize (edits->notes.size(), false);

    for (size_t i = 0; i < edits->notes.size(); ++i)
    {
        if ((int) i != index && ! (isSelected ((size_t) index) && isSelected (i)))
            continue;

        edits->notes[i].bypassed = bypass;
        edits->touched[i] = true;
    }

    edits->bump();

    if (onEdit)
        onEdit();

    repaint();
}

//==============================================================================
void NoteGrid::setTool (Tool newTool)
{
    if (tool == newTool)
        return;

    tool = newTool;
    draggingNote = -1;
    setMouseCursor (MouseCursor::NormalCursor);
    hoveredNote = -1;
    repaint();
}

bool NoteGrid::isValueTool() const noexcept
{
    return tool == Tool::modulation || tool == Tool::correction || tool == Tool::volume;
}

float NoteGrid::valueOf (const pb::Note& n) const noexcept
{
    switch (tool)
    {
        case Tool::modulation: return n.vibratoScale;
        case Tool::correction: return n.correctAmount;
        case Tool::volume:     return n.gainDb;
        case Tool::select:
        case Tool::bypass:     break;
    }

    return 0.0f;
}

void NoteGrid::setValueOf (pb::Note& n, float value) const noexcept
{
    switch (tool)
    {
        case Tool::modulation: n.vibratoScale = value; break;
        case Tool::correction: n.correctAmount = value; break;
        case Tool::volume:     n.gainDb = value; break;
        case Tool::select:
        case Tool::bypass:     break;
    }
}

String NoteGrid::valueText (float value) const
{
    switch (tool)
    {
        case Tool::modulation: return "Modulation  " + String (roundToInt (value * 100.0f)) + " %";
        case Tool::correction: return "Correction  " + String (roundToInt (value * 100.0f)) + " %";
        case Tool::volume:     return "Volume  " + String (value > 0.05f ? "+" : "") + String (value, 1) + " dB";
        case Tool::select:
        case Tool::bypass:     break;
    }

    return {};
}

void NoteGrid::drawToolReadout (Graphics& g)
{
    // A value tool says what it is setting on the note in hand, or the one
    // under the pointer, right over it.
    if (edits == nullptr || ! isValueTool())
        return;

    const auto index = draggingNote >= 0 ? draggingNote : hoveredNote;

    if (index < 0 || (size_t) index >= edits->notes.size())
        return;

    const auto text = valueText (valueOf (edits->notes[(size_t) index]));
    const auto font = sobre::text (12.0f);
    const auto blob = blobFor ((size_t) index);
    const auto width = GlyphArrangement::getStringWidth (font, text) + 22.0f;

    auto pill = Rectangle<float> (width, 22.0f).withCentre ({ jmax (blob.getX() + width * 0.5f, blob.getCentreX()), blob.getY() - 16.0f });

    if (pill.getY() < 4.0f)
        pill.setY (blob.getBottom() + 5.0f);

    pill = pill.constrainedWithin (getLocalBounds().toFloat().withHeight (plotHeight()).withTrimmedLeft (kRulerWidth + 2.0f).reduced (4.0f));

    sobre::box (g, pill, false, 6.0f);

    g.setColour (mist);
    g.setFont (font);
    g.drawText (text, pill, Justification::centred, false);
}

void NoteGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    // Some systems turn Shift + wheel into a sideways wheel and some do not,
    // so the modified gestures take whichever axis actually moved.
    const auto amount = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : wheel.deltaX;
    const auto span = viewHighCents - viewLowCents;

    auto scrollTime = [this] (float notches)
    {
        if (analysis == nullptr)
            return;

        const auto shift = (int64_t) (-notches * kScrollPerNotch * (float) viewLength);
        viewStart = jlimit ((int64_t) 0, jmax ((int64_t) 0, analysis->numSamples - viewLength),
                            viewStart + shift);
    };

    auto setPitchView = [this] (float low, float newSpan)
    {
        viewLowCents  = jlimit (kLowestCents, jmax (kLowestCents, kHighestCents - newSpan), low);
        viewHighCents = viewLowCents + newSpan;
    };

    const auto zooming = e.mods.isCtrlDown() || e.mods.isCommandDown();

    if (e.mods.isAltDown() || (zooming && e.mods.isShiftDown()))
    {
        // Vertical zoom about the pointer.
        const auto anchor = yToCents (e.position.y);
        const auto factor = std::pow (1.2f, -amount * 3.0f);
        const auto newSpan = jlimit (kMinSemitonesVisible * 100.0f,
                                     kMaxSemitonesVisible * 100.0f, span * factor);
        const auto frac = (anchor - viewLowCents) / jmax (1.0f, span);

        setPitchView (anchor - newSpan * frac, newSpan);
    }
    else if (zooming)
    {
        if (analysis == nullptr)
            return;

        // Horizontal zoom about the pointer.
        const auto anchor = xToTime (e.position.x);
        const auto factor = std::pow (1.2, -amount * 3.0);
        const auto newLength = (int64_t) jlimit (1024.0, (double) jmax ((int64_t) 1024, analysis->numSamples),
                                                 (double) viewLength * factor);
        const auto frac = (double) (anchor - viewStart) / (double) jmax ((int64_t) 1, viewLength);

        viewStart = jlimit ((int64_t) 0, jmax ((int64_t) 0, analysis->numSamples - newLength),
                            anchor - (int64_t) (frac * (double) newLength));
        viewLength = newLength;
    }
    else if (e.mods.isShiftDown())
    {
        scrollTime (amount);
    }
    else
    {
        // The plain wheel walks up and down the keyboard; a trackpad's
        // sideways movement goes along the take.
        setPitchView (viewLowCents + wheel.deltaY * kScrollPerNotch * span, span);
        scrollTime (wheel.deltaX);
    }

    updateScrollBars();
    repaint();
}
void NoteGrid::resized()
{
    const auto plot = roundToInt (plotHeight());
    pitchBar.setBounds (getWidth() - kScrollBarSize, 0, kScrollBarSize, plot);

    // The scroll bar of the time takes what the texts of the foot leave it.
    const auto widthOf = [] (const String& text) { return text.isEmpty() ? 0 : roundToInt (GlyphArrangement::getStringWidth (sobre::mono (12.0f), text)) + 14; };
    const auto left = 14 + jmin (widthOf (footLeft), getWidth() * 2 / 5) + 12;
    const auto right = 16 + jmin (widthOf (footRight), getWidth() * 2 / 5) + 12;
    timeBar.setBounds (left, plot + ((int) kFootHeight - kScrollBarSize) / 2, jmax (40, getWidth() - left - right), kScrollBarSize);

    repaint();
}

} // namespace onirique
