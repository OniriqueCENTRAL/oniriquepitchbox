// Onirique PitchBox — the note editor
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "../model/Analysis.h"
#include "../model/EditState.h"
#include "Theme.h"

namespace onirique
{

using namespace juce;

/** Draws the take as notes over a pitch grid, and lets the user move them.

    The sung pitch curve is drawn over the notes rather than replaced by them: the whole difficulty of tuning a vocal is seeing where a note actually
    sits against where it is being pulled, and a row of rectangles alone hides
    exactly that.
*/
class NoteGrid final : public Component,
                       private ScrollBar::Listener
{
public:
    NoteGrid();

    /** What a press on a note does. The selection works the same with every
        tool: a click on empty grid, or a box drawn over it, picks the notes.

        - select:     moves the note up and down (onto the scale; Alt is free).
        - modulation: drag up or down to keep more or less of the movement
                      sung inside the note (vibrato, scoops, drift), 0 to 200 %.
        - correction: drag to set how far the note is pulled onto its target.
        - volume:     drag to turn the note up or down, in dB.
        - bypass:     a click takes the note out of the correction, or back in.

        A drag on a selected note changes every selected note by the same
        amount; Shift makes it finer; a double click puts the value back. */
    enum class Tool { select, modulation, correction, volume, bypass };

    void setTool (Tool);
    Tool getTool() const noexcept { return tool; }

    /** Where the note is drawn, in this component; for tests and tools. */
    Rectangle<float> getNoteBounds (int index) const
    {
        return edits != nullptr && index >= 0 && (size_t) index < edits->notes.size() ? blobFor ((size_t) index) : Rectangle<float>();
    }

    /** Callback fired whenever the user changes something. The editor pushes
        the change into the ARA audio modification, which notifies the host,
        which is what makes the edit audible on the next buffer. */
    std::function<void()> onEdit;

    /** Fired once per gesture, just before its first change, so the editor can
        take the snapshot that undo will come back to. */
    std::function<void()> onBeginEdit;

    /** The note the user is holding down and where in the take they hold it,
        or -1 on release. */
    std::function<void (int, int64_t)> onAudition;

    std::function<void()> onSelectionChanged;

    /** A click on empty grid, not a drag: where in the take it was. */
    std::function<void (int64_t)> onLocate;

    /** Indices into the edit state's notes. Clicking a note selects it, Ctrl
        or Shift adds to the selection, and dragging over empty grid draws a
        box around several; whatever is done to one selected note is done to
        all of them. */
    std::vector<int> getSelection() const;

    void setAnalysis (pb::Analysis::Ptr);
    void setEditState (pb::EditState* state) { edits = state; repaint(); }

    void paint (Graphics&) override;
    void resized() override;

    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMove (const MouseEvent&) override;

    void setStatus (String newStatus, float newProgress);

    /** Written in the foot, either side of the scroll bar: how many notes,
        and what playback is doing. */
    void setFoot (const String& left, const String& right);

    /** Where the host's transport is, in take samples. While it is running the
        view pages along so the line never leaves it. */
    void setPlayhead (int64_t sample, bool visible, bool playing);
    void zoomToFit();

private:
    void scrollBarMoved (ScrollBar*, double newRangeStart) override;

    /** Brings the two scroll bars back in line with the view. Called after
        anything that moves or zooms it. */
    void updateScrollBars();

    int noteAt (Point<float>) const;
    Rectangle<float> blobFor (size_t index) const;
    bool isSelected (size_t index) const;
    void fitSelectionToNotes();
    void selectionChanged();
    float timeToX (int64_t sample) const;
    int64_t xToTime (float x) const;
    float centsToY (float cents) const;
    float yToCents (float y) const;

    /** The height of the note area, the foot left out. */
    float plotHeight() const;
    float noteHeight() const;

    void drawGrid (Graphics&);
    void drawKeyboard (Graphics&);
    void drawFoot (Graphics&);
    void drawOutline (Graphics&, const pb::Note&, Rectangle<float> blob, Colour);
    void drawPitchCurve (Graphics&);
    void drawNotes (Graphics&);
    void drawToolReadout (Graphics&);

    /** The value a value tool sets on a note, and its range. */
    bool isValueTool() const noexcept;
    float valueOf (const pb::Note&) const noexcept;
    void setValueOf (pb::Note&, float) const noexcept;
    String valueText (float) const;
    void toggleBypass (int index);

    pb::Analysis::Ptr analysis;
    pb::EditState* edits = nullptr;

    // Visible window, in samples and in cents.
    int64_t viewStart = 0, viewLength = 1;
    float viewLowCents = 4000.0f, viewHighCents = 8400.0f;

    int   draggingNote = -1;
    int   hoveredNote = -1;
    float dragStartCents = 0.0f;
    bool  dragChanged = false;
    std::vector<float> dragStartTargets;
    std::vector<float> dragStartValues;
    float dragStartY = 0.0f;
    Tool tool = Tool::select;
    std::vector<bool>  dragWasTouched;

    std::vector<char> selected, lassoBase;
    bool lassoing = false;
    Point<float> lassoStart, lassoEnd;

    String status, footLeft, footRight;
    float progress = 0.0f;

    int64_t playhead = 0;
    bool playheadVisible = false;

    ScrollBar timeBar { false }, pitchBar { true };

    // Dragging with the middle or right button slides the view about.
    bool panning = false;
    Point<float> panStart;
    int64_t panStartTime = 0;
    float panStartLowCents = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteGrid)
};

} // namespace onirique
