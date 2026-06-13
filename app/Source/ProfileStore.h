#pragma once

#include <JuceHeader.h>
#include "GameLogic.h"

/*
    The global progression profile (docs/specs/app.md -> persistence, locked):
    one JSON file shared by every instance, read-merge-write with an atomic
    rename on save, .bak fallback + corrupt-aside on load, and the
    never-write-back rule for profiles from a newer app version.

    UI/message thread only — never touch this from the audio thread.
*/
class ProfileStore
{
public:
    ProfileStore();                                   // platform default path
    explicit ProfileStore (const juce::File& profileFile);

    // Load order (app.md -> error recovery): profile -> .bak -> fresh.
    // A good main-file load refreshes the .bak; an unparseable main file is
    // moved aside (never deleted) before falling back.
    freqhunter::ProfileData load();

    // Read-merge-write + atomic rename. Returns false if nothing was written
    // (unwritable target, or the on-disk profile is from a newer app version).
    bool save (const freqhunter::ProfileData& current);

    // JSON adapters for the WebView UI (app.md schema). loadProfileJson() is
    // handed to the front-end at startup (initialisationData); saveProfileJson()
    // takes the UI's snapshot and runs it through save() (read-merge-write), so
    // on-disk lifetime counters survive even though the UI only sends progress.
    juce::String loadProfileJson();
    bool saveProfileJson (const juce::String& json);

    const juce::File& getFile() const noexcept   { return file; }

private:
    juce::File file;
    bool canWriteBack = true;   // false once a newer-schema profile is seen

    juce::File backupFile() const;
    juce::File corruptFile() const;

    static juce::var toVar (const freqhunter::ProfileData&);
    static bool fromVar (const juce::var&, freqhunter::ProfileData& out, int& schemaRead);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProfileStore)
};
