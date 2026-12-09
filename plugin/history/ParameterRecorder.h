// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Takes the settings the user changes into the global history. It listens to every parameter and keeps what changes
// inside a gesture (the interface begins one when a knob is grabbed, a button clicked, a menu chosen, and ends it) or
// inside a group the code opens (a preset sets many parameters at once): when the outermost one ends, each parameter
// that moved is one ParameterEdit, from the value it had when the gesture began to the one it ended on. All of them
// belong to one step. What the host automates is no gesture of ours and never enters the history, and neither does
// what an undo or a redo writes back.
//
// Not the AudioProcessorValueTreeState's UndoManager: it keeps whatever its timer carries from the parameters to its
// tree, host automation included, and a loaded session empties it.
// Message thread only (callbacks from other threads, the host's, are ignored).
#pragma once

#include <atomic>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

class EditHistory;
class GRMGuitarProcessor;

class ParameterRecorder : private juce::AudioProcessorParameter::Listener
{
public:
    ParameterRecorder(EditHistory &history, GRMGuitarProcessor &processor);
    ~ParameterRecorder() override;

    // a gesture or a group begins (nests): the first one opens a new step of the history, the last one to end closes it
    void open();
    void close();

    // the parameter `id` set to `normalised` (0 to 1), as a gesture the host hears; not recorded as an edit
    bool write(const juce::String &id, float normalised);
    // an undo or a redo is writing a parameter now: what listens to gestures (the tuning's copy of the list's notes,
    // made when the user chooses Custom) must not take it for the user's hand
    static bool isReplaying() { return replaying; }

private:
    void parameterValueChanged(int index, float newValue) override;
    void parameterGestureChanged(int index, bool starting) override;

    EditHistory &history;
    GRMGuitarProcessor &processor;
    std::vector<juce::AudioProcessorParameter *> parameters;
    std::vector<juce::String> ids;
    std::unique_ptr<std::atomic<float>[]> known; // each parameter's value as last heard (any thread)
    std::map<int, std::pair<float, float>> pending; // parameter index -> (value before, value now), while a gesture is open
    int depth = 0;
    static inline thread_local bool replaying = false; // set by write, on the message thread, for the call
};
