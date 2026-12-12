#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>

namespace autodeco {

/// Moves every object in a GD object string by (dx, dy).
std::string shiftObjectString(std::string const& objects, float dx, float dy);

/// Creates objects (generated around the origin) at the center of the editor view,
/// registers one Undo entry and recolors them. Returns the number of objects created (0 = failure).
size_t placeObjectsAtView(EditorUI* ui, std::string const& relativeObjects, bool selectAfter = true);

/// Creates objects at absolute positions (+Undo, recolor). Returns count (0 = failure).
size_t createObjectsAbsolute(EditorUI* ui, std::string const& objects, bool selectAfter = true);

struct HistoryEntry {
    std::string label;
    size_t count = 0;
    std::string data; // object string around the origin
};

/// User-adjustable maximum number of objects per action (saved per account).
int maxObjectLimit();
void cycleMaxObjectLimit();
std::string maxObjectLimitText();

std::vector<HistoryEntry> loadHistory();
void addHistory(HistoryEntry entry);
void removeHistory(size_t index);

} // namespace autodeco
