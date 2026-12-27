#pragma once

#include <juce_core/juce_core.h>

// Words in the interface that differ between Windows and macOS.
namespace platform
{
#if JUCE_MAC
inline const juce::String trash ("Trash"), os ("macOS"), undoKey ("Cmd+Z"), redoKey ("Cmd+Shift+Z"), zoomKey ("Cmd");
#else
inline const juce::String trash ("Recycle Bin"), os ("Windows"), undoKey ("Ctrl+Z"), redoKey ("Ctrl+Y"), zoomKey ("Ctrl");
#endif
inline const juce::String deleteToTrash ("Delete (to the " + trash + ")");
} // namespace platform
