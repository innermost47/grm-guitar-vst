// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "PresetBar.h"

using grmg::models::Preset;

PresetBar::PresetBar(PresetLibrary *source) : library(source ? source : &*sharedLibrary)
{
    menu.setTextWhenNothingSelected("Presets");
    menu.setTooltip("Presets: a whole guitar's sound at once (its patterns and its mixer strip stay)");
    menu.onChange = [this]
    { choose(menu.getSelectedId() - 1); };
    saveButton.onClick = [this]
    { openSave(); };
    deleteButton.onClick = [this]
    { openDelete(); };
    for (auto *c : std::initializer_list<juce::Component *>{&menu, &saveButton, &deleteButton})
        addAndMakeVisible(c);
    addMouseListener(this, true);
    refresh();
}

void PresetBar::refresh()
{
    shown = library->list();
    menu.clear(juce::dontSendNotification);
    std::string category;
    for (size_t k = 0; k < shown.size(); ++k)
    {
        const auto &preset = shown[k];
        if (preset.category != category)
        {
            category = preset.category;
            menu.addSectionHeading(juce::String(category));
        }
        menu.addItem(juce::String(preset.name), (int)k + 1);
    }
    marked = false;
    followed.reset(); // the menu was built again: it shows nothing yet
    follow();
}

void PresetBar::follow(int guitar)
{
    const auto name = currentName ? currentName() : juce::String();
    if (!followed || *followed != name || guitar != followedGuitar)
    {
        if (marked && menu.getSelectedId() > 0)
            menu.changeItemText(menu.getSelectedId(), *followed);
        marked = false;
        followed = name;
        followedGuitar = guitar;
        int current = 0;
        for (size_t k = 0; k < shown.size(); ++k)
            if (juce::String(shown[k].name) == name && (current == 0 || shown[k].factory))
                current = (int)k + 1;
        if (current > 0)
            menu.setSelectedId(current, juce::dontSendNotification);
        else
            menu.setText(name, juce::dontSendNotification);
        const auto *preset = selected();
        deleteButton.setEnabled(preset && !preset->factory);
        isDirty = preset && dirtyCheck ? dirtyCheck(*preset) : std::function<bool()>{};
    }
    const bool dirty = isDirty && isDirty();
    if (dirty != marked && menu.getSelectedId() > 0)
    {
        const int id = menu.getSelectedId();
        marked = dirty;
        menu.changeItemText(id, dirty ? name + " *" : name);
        menu.setSelectedId(id, juce::dontSendNotification);
    }
}

const Preset *PresetBar::selected() const
{
    const int k = menu.getSelectedId() - 1;
    return k >= 0 && k < (int)shown.size() ? &shown[(size_t)k] : nullptr;
}

void PresetBar::choose(int index)
{
    if (index < 0 || index >= (int)shown.size())
        return;
    const auto preset = shown[(size_t)index];
    if (apply)
        apply(preset);
    refresh();
}

bool PresetBar::save(const juce::String &name)
{
    const auto trimmed = name.trim();
    if (trimmed.isEmpty() || !capture)
        return false;
    const auto preset = capture(trimmed.toStdString());
    if (!library->save(preset))
        return false;
    if (apply)
        apply(preset); // the guitar is that preset now (nothing it sounds changes)
    refresh();
    return true;
}

bool PresetBar::remove(const Preset &preset)
{
    if (preset.factory || !library->remove(preset.name))
        return false;
    if (changeName)
        changeName(preset.name, {});
    refresh();
    return true;
}

void PresetBar::openSave()
{
    if (!showDialog)
        return;
    auto dialog = std::make_unique<Modal>("Save the preset");
    const bool custom = selected() && !selected()->factory;
    dialog->setMessage(custom ? "Keep the name to update the sound. Change it to rename the stored preset without saving edits. Save copy keeps both presets."
                              : "Save this guitar's sound as a custom preset. Factory names are protected. Patterns and mixer settings stay separate.");
    // a name ready to save, selected so that typing replaces it: one of the user's own presets keeps its name (it is
    // replaced), else a free one. Saving never waits for the keyboard (a host may keep it: Bitwig, 02/12/2026)
    const auto *mine = selected();
    const juce::String ready = mine != nullptr && !mine->factory ? juce::String(mine->name)
                                                                 : juce::String(library->freeName(ui::PRESET_NEW_NAME));
    auto &field = dialog->addTextField("Preset name", ui::PRESET_NAME_MAX);
    field.setText(ready, false);
    field.setSelectAllWhenFocused(true);
    field.selectAll();
    dialog->addButton("Cancel");
    const auto writeSound = [this, &field, ready, custom]
    {
        const auto typed = field.getText().trim();
        const auto name = typed.isNotEmpty() ? typed : ready;
        if ((!custom || name != ready) && library->userHas(name.toStdString()))
            return openFailure("This name already exists. Select that preset first to update it.");
        if (!save(name))
            openFailure("The preset \"" + name + "\" could not be saved. Check the name and folder permissions.");
    };
    auto *copy = custom ? &dialog->addButton("Save copy", [this, &field, ready, writeSound]
    {
        const auto name = field.getText().trim();
        if (name.isEmpty() || name == ready)
            return openFailure("Choose a new name to save a copy.");
        writeSound();
    }) : nullptr;
    auto &primary = dialog->addButton("Save", [this, &field, ready, custom, writeSound]
    {
        const auto name = field.getText().trim();
        if (!custom || name == ready)
            return writeSound();
        if (!library->rename(ready.toStdString(), name.toStdString()))
            return openFailure("Cannot rename this preset. Choose a new, unused name and check folder permissions.");
        if (changeName)
            changeName(ready, name);
        refresh();
    });
    if (copy)
    {
        field.onTextChange = [&field, ready, copy, &primary]
        {
            const auto name = field.getText().trim();
            const bool changing = name.isNotEmpty() && name != ready;
            copy->setEnabled(changing);
            primary.setEnabled(name.isNotEmpty());
            primary.setButtonText(changing ? "Rename" : "Save");
        };
        field.onTextChange();
    }
    field.onReturnKey = [&primary]
    {
        if (primary.isEnabled())
            primary.onClick();
    };
    showDialog(std::move(dialog));
}

void PresetBar::openDelete()
{
    const auto *preset = selected();
    if (!showDialog || preset == nullptr || preset->factory)
        return;
    auto dialog = std::make_unique<Modal>("Delete the preset");
    dialog->setMessage("\"" + juce::String(preset->name) + "\" will be gone from the menu of every project. The guitars "
                       "that use it keep their sound.");
    dialog->addButton("Cancel");
    dialog->addButton("Delete", [this, target = *preset]
                      {
        if (!remove(target))
            openFailure("The preset \"" + juce::String(target.name) + "\" could not be deleted from " + library->getFolder().getFullPathName() + "."); });
    showDialog(std::move(dialog));
}

void PresetBar::openFailure(const juce::String &what)
{
    auto dialog = std::make_unique<Modal>("The preset is not changed");
    dialog->setMessage(what);
    dialog->addButton("Close");
    showDialog(std::move(dialog));
}

void PresetBar::mouseEnter(const juce::MouseEvent &)
{
    refresh(); // a preset saved by another instance of the plugin
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    const int icon = area.getHeight();
    deleteButton.setBounds(area.removeFromRight(icon));
    area.removeFromRight(4);
    saveButton.setBounds(area.removeFromRight(icon));
    area.removeFromRight(6);
    menu.setBounds(area);
}
