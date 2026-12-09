// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "ParameterRecorder.h"
#include "EditHistory.h"
#include "../PluginProcessor.h"

ParameterRecorder::ParameterRecorder(EditHistory &h, GRMGuitarProcessor &p) : history(h), processor(p)
{
    const auto &all = processor.getParameters();
    known = std::make_unique<std::atomic<float>[]>((size_t)all.size());
    for (auto *parameter : all)
    {
        const auto *withId = dynamic_cast<juce::AudioProcessorParameterWithID *>(parameter);
        const int index = parameter->getParameterIndex();
        if (withId == nullptr || index < 0 || index >= all.size())
            continue;
        if ((size_t)index >= parameters.size())
        {
            parameters.resize((size_t)index + 1, nullptr);
            ids.resize((size_t)index + 1);
        }
        parameters[(size_t)index] = parameter;
        ids[(size_t)index] = withId->paramID;
        known[(size_t)index].store(parameter->getValue());
        parameter->addListener(this);
    }
}

ParameterRecorder::~ParameterRecorder()
{
    for (auto *parameter : parameters)
        if (parameter != nullptr)
            parameter->removeListener(this);
}

void ParameterRecorder::open()
{
    if (depth++ == 0)
        history.beginStep();
}

void ParameterRecorder::close()
{
    if (depth == 0 || --depth > 0)
        return;
    auto moved = std::move(pending);
    pending.clear();
    for (const auto &[index, values] : moved)
        if (std::abs(values.first - values.second) > 1e-6f)
            history.recordParameterEdit(ids[(size_t)index], values.first, values.second);
}

bool ParameterRecorder::write(const juce::String &id, float normalised)
{
    auto *parameter = processor.params.getParameter(id);
    if (parameter == nullptr)
        return false;
    const juce::ScopedValueSetter<bool> quiet(replaying, true);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(normalised);
    parameter->endChangeGesture();
    return true;
}

void ParameterRecorder::parameterValueChanged(int index, float newValue)
{
    if (index < 0 || (size_t)index >= parameters.size() || parameters[(size_t)index] == nullptr)
        return;
    const float was = known[(size_t)index].exchange(newValue);
    if (!juce::MessageManager::existsAndIsCurrentThread() || replaying || depth == 0)
        return;
    const auto [at, first] = pending.try_emplace(index, was, newValue);
    if (!first)
        at->second.second = newValue;
}

void ParameterRecorder::parameterGestureChanged(int index, bool starting)
{
    if (index < 0 || (size_t)index >= parameters.size() || !juce::MessageManager::existsAndIsCurrentThread() || replaying)
        return;
    if (starting)
        open();
    else
        close();
}
