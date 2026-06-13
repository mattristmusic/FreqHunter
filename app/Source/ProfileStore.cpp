#include "ProfileStore.h"

using freqhunter::ProfileData;

namespace
{
    // macOS: ~/Library/Application Support · Windows: %APPDATA% ·
    // Linux: ~/.config — per the app-spec profile paths.
    juce::File defaultProfileFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("FreqHunter")
                   .getChildFile ("profile.json");
    }

    juce::int64 asInt64 (const juce::var& v, juce::int64 fallback = 0)
    {
        return v.isVoid() ? fallback : (juce::int64) v;
    }
}

ProfileStore::ProfileStore() : ProfileStore (defaultProfileFile()) {}

ProfileStore::ProfileStore (const juce::File& profileFile) : file (profileFile) {}

juce::File ProfileStore::backupFile() const
{
    return file.getSiblingFile (file.getFileName() + ".bak");
}

juce::File ProfileStore::corruptFile() const
{
    return file.getSiblingFile (file.getFileName() + ".corrupt-"
                                + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"));
}

juce::var ProfileStore::toVar (const ProfileData& p)
{
    auto* tiers = new juce::DynamicObject();
    tiers->setProperty ("perfect", (juce::int64) p.lifetime.tierCounts[0]);
    tiers->setProperty ("good",    (juce::int64) p.lifetime.tierCounts[1]);
    tiers->setProperty ("close",   (juce::int64) p.lifetime.tierCounts[2]);
    tiers->setProperty ("miss",    (juce::int64) p.lifetime.tierCounts[3]);

    auto* lifetime = new juce::DynamicObject();
    lifetime->setProperty ("totalXpEarned", (juce::int64) p.lifetime.totalXpEarned);
    lifetime->setProperty ("roundsPlayed",  (juce::int64) p.lifetime.roundsPlayed);
    lifetime->setProperty ("bestStreak",    p.lifetime.bestStreak);
    lifetime->setProperty ("tierCounts",    juce::var (tiers));

    auto* root = new juce::DynamicObject();
    root->setProperty ("schemaVersion", p.schemaVersion);
    root->setProperty ("level",         p.bank.level);
    root->setProperty ("xpIntoLevel",   p.bank.xpIntoLevel);
    root->setProperty ("lifetime",      juce::var (lifetime));
    root->setProperty ("updatedAtUtc",  juce::Time::getCurrentTime().toISO8601 (true));
    return juce::var (root);
}

bool ProfileStore::fromVar (const juce::var& v, ProfileData& out, int& schemaRead)
{
    auto* obj = v.getDynamicObject();
    if (obj == nullptr || ! obj->hasProperty ("schemaVersion"))
        return false;   // missing/unparseable version => treat as corrupt

    schemaRead = (int) obj->getProperty ("schemaVersion");
    if (schemaRead < 1)
        return false;

    ProfileData p;
    p.bank.level       = freqhunter::clampLevel ((int) obj->getProperty ("level"));
    p.bank.xpIntoLevel = juce::jlimit (0, freqhunter::xpThresholdForLevel (p.bank.level),
                                       (int) obj->getProperty ("xpIntoLevel"));

    if (auto* lifetime = obj->getProperty ("lifetime").getDynamicObject())
    {
        p.lifetime.totalXpEarned = asInt64 (lifetime->getProperty ("totalXpEarned"));
        p.lifetime.roundsPlayed  = asInt64 (lifetime->getProperty ("roundsPlayed"));
        p.lifetime.bestStreak    = (int) asInt64 (lifetime->getProperty ("bestStreak"));

        if (auto* tiers = lifetime->getProperty ("tierCounts").getDynamicObject())
        {
            p.lifetime.tierCounts[0] = asInt64 (tiers->getProperty ("perfect"));
            p.lifetime.tierCounts[1] = asInt64 (tiers->getProperty ("good"));
            p.lifetime.tierCounts[2] = asInt64 (tiers->getProperty ("close"));
            p.lifetime.tierCounts[3] = asInt64 (tiers->getProperty ("miss"));
        }
    }

    out = p;
    return true;
}

ProfileData ProfileStore::load()
{
    auto tryRead = [this] (const juce::File& f, ProfileData& out) -> bool
    {
        if (! f.existsAsFile())
            return false;
        int schema = 0;
        if (! fromVar (juce::JSON::parse (f.loadFileAsString()), out, schema))
            return false;
        if (schema > freqhunter::kProfileSchemaVersion)
            canWriteBack = false;   // read what we know, never overwrite a newer profile
        return true;
    };

    ProfileData loaded;
    if (tryRead (file, loaded))
    {
        if (canWriteBack)
            file.copyFileTo (backupFile());   // keep a copy of the last good load
        return loaded;
    }

    if (file.existsAsFile())
        file.moveFileTo (corruptFile());      // aside, never deleted — may be recoverable

    if (tryRead (backupFile(), loaded))
        return loaded;

    return {};   // fresh profile
}

bool ProfileStore::save (const ProfileData& current)
{
    if (! canWriteBack)
        return false;

    // Re-read and merge immediately before writing, so a racing instance's
    // progress survives (lost updates become harmless, not prevented).
    ProfileData merged = current;
    if (file.existsAsFile())
    {
        ProfileData onDisk;
        int schema = 0;
        if (fromVar (juce::JSON::parse (file.loadFileAsString()), onDisk, schema))
        {
            if (schema > freqhunter::kProfileSchemaVersion)
            {
                canWriteBack = false;
                return false;
            }
            merged = freqhunter::merge (current, onDisk);
        }
    }

    if (! file.getParentDirectory().createDirectory())
        return false;

    juce::TemporaryFile temp (file);
    if (! temp.getFile().replaceWithText (juce::JSON::toString (toVar (merged))))
        return false;

    return temp.overwriteTargetFileWithTemporary();   // atomic rename over the original
}

juce::String ProfileStore::loadProfileJson()
{
    return juce::JSON::toString (toVar (load()));
}

bool ProfileStore::saveProfileJson (const juce::String& json)
{
    freqhunter::ProfileData p;
    int schema = 0;
    if (! fromVar (juce::JSON::parse (json), p, schema))
        return false;
    return save (p);   // read-merge-write preserves on-disk lifetime counters
}
