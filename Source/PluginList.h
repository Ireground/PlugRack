#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Finds VST3 files in the folders REAPER is set to scan (Options > Preferences > Plug-ins > VST),
// read from reaper.ini, plus the standard VST3 folder. Listing files is instant: plugins are only
// opened when you pick one.
namespace PluginList
{
    struct Entry
    {
        juce::String name;      // file name without .vst3
        juce::String path;      // full path of the .vst3 bundle or file
    };

    inline juce::File findReaperIni()
    {
        // portable install: reaper.ini next to the REAPER executable (the host)
        const auto exeDir = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getParentDirectory();
        if (exeDir.getChildFile ("reaper.ini").existsAsFile())
            return exeDir.getChildFile ("reaper.ini");

       #if JUCE_WINDOWS
        const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        return appData.getChildFile ("REAPER").getChildFile ("reaper.ini");
       #elif JUCE_MAC
        return juce::File ("~/Library/Application Support/REAPER/reaper.ini");
       #else
        return juce::File ("~/.config/REAPER/reaper.ini");
       #endif
    }

    inline juce::String expandEnv (juce::String s)
    {
        // REAPER stores plain paths, but expand %VAR% just in case
        int start;
        while ((start = s.indexOfChar ('%')) >= 0)
        {
            const int end = s.indexOfChar (start + 1, '%');
            if (end < 0) break;
            const auto var = s.substring (start + 1, end);
            const auto val = juce::SystemStats::getEnvironmentVariable (var, {});
            s = s.substring (0, start) + val + s.substring (end + 1);
        }
        return s;
    }

    inline juce::FileSearchPath searchPath (juce::String* sourceDescription = nullptr)
    {
        juce::FileSearchPath path;
        juce::String source = "Default VST3 folder";

        const auto ini = findReaperIni();
        if (ini.existsAsFile())
        {
            juce::StringArray lines;
            ini.readLines (lines);
            bool inReaper = false;
            for (auto& l : lines)
            {
                const auto t = l.trim();
                if (t.startsWithChar ('[')) { inReaper = t.equalsIgnoreCase ("[reaper]"); continue; }
                if (! inReaper) continue;
                for (auto key : { "vstpath64=", "vstpath=" })
                    if (t.startsWithIgnoreCase (key))
                    {
                        for (auto p : juce::StringArray::fromTokens (t.fromFirstOccurrenceOf ("=", false, false), ";", "\""))
                        {
                            p = expandEnv (p.trim());
                            while (p.endsWithChar ('*') || p.endsWithChar ('\\') || p.endsWithChar ('/'))
                                p = p.dropLastCharacters (1);
                            if (p.isNotEmpty() && juce::File::isAbsolutePath (p) && juce::File (p).isDirectory())
                                path.addIfNotAlreadyThere (juce::File (p));
                        }
                        source = "REAPER's VST folders (" + ini.getFullPathName() + ")";
                    }
            }
        }

        // always include the standard VST3 location
        juce::VST3PluginFormat vst3;
        const auto defaults = vst3.getDefaultLocationsToSearch();
        for (int i = 0; i < defaults.getNumPaths(); ++i)
            if (defaults[i].isDirectory())
                path.addIfNotAlreadyThere (defaults[i]);

        if (sourceDescription != nullptr) *sourceDescription = source;
        return path;
    }

    inline std::vector<Entry> scan (juce::String* sourceDescription = nullptr)
    {
        std::vector<Entry> result;
        juce::VST3PluginFormat vst3;
        const auto ids = vst3.searchPathsForPlugins (searchPath (sourceDescription), true, false);
        for (auto& id : ids)
        {
            const juce::File f (id);
            const auto name = f.getFileNameWithoutExtension();
            if (name.containsIgnoreCase ("PlugRack")) continue;   // no PlugRack inside PlugRack
            result.push_back ({ name, id });
        }
        std::sort (result.begin(), result.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
        result.erase (std::unique (result.begin(), result.end(), [] (auto& a, auto& b) { return a.path == b.path; }), result.end());
        return result;
    }

    // Reads the plugin(s) inside one .vst3 (uses moduleinfo.json when the plugin has one, which is instant).
    inline juce::OwnedArray<juce::PluginDescription> describe (const juce::String& path)
    {
        juce::OwnedArray<juce::PluginDescription> out;
        juce::VST3PluginFormat vst3;
        vst3.findAllTypesForFile (out, path);
        return out;
    }
}
