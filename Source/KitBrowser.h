#pragma once

#include "KitDesign.h"

namespace ts::kit
{
/** Kitsmith's library: every built-in kit with a category, a description and tags (genre, mood, character,
    intensity, style), searched and filtered by the BROWSE page. With a filter set, the dice breed from the
    kits it lets through: a base kit, each unlocked pad taken from it or (now and then) from another of them,
    nudged, and their effects and master chain with them - so "Industrial + Distorted" rolls kits that are. */
struct KitInfo
{
    juce::String name, category, description, style;   // style: Classic, Acoustic, Designed, Hybrid, Brutal
    juce::StringArray genre, mood, character;
    juce::String intensity;
    /** Its own tags, and the browser's words they come under. */
    juce::StringArray allTags() const;
    /** The first few of those words. */
    juce::String tagLine() const;
};
/** A word that is only for the dice: no kit on the shelf is made of the user's own sounds. */
inline const char* const yourSamples = "Your samples";

const std::vector<KitInfo>& kitLibrary();
int findKitInfo (const juce::String& name);
/** The browser's words, in groups. */
const std::vector<std::pair<juce::String, juce::StringArray>>& kitTagGroups();
/** The library's categories, in order. */
juce::StringArray libraryCategories();

struct KitFilter
{
    juce::String category, search;
    juce::StringArray tags;      // every one must match
    bool favourites = false;
    bool isEmpty() const { return category.isEmpty() && search.isEmpty() && tags.isEmpty() && ! favourites; }
    juce::String describe() const;   // "Industrial, Distorted"
};
/** The kits a filter lets through (indices into kitLibrary()). */
std::vector<int> filterKits (const KitFilter&);

/** Favourite kits, shared by every Kitsmith (AppData/Kitsmith/Favourites.txt). */
juce::StringArray& kitFavourites();
void saveKitFavourites();
void toggleKitFavourite (const juce::String& name);

/** Any built-in kit as a designed kit (the hybrid and classic ones converted): what the breeding works on. */
DesignedKit kitSnapshot (const juce::String& name);
/** A new kit bred from the pool (indices into kitLibrary()): a base, each pad from it or another, nudged by
    `nudge` (0..1). The result is named "Base-ish". */
DesignedKit breedKit (const std::vector<int>& pool, juce::Random&, float nudge = 0.12f);
/** A pad, nudged. */
DesignedKit::Pad nudgedPad (DesignedKit::Pad, juce::Random&, float nudge);
/** One pad bred from the pool. */
DesignedKit::Pad breedPad (const std::vector<int>& pool, int pad, juce::Random&, float nudge = 0.12f);
} // namespace ts::kit
