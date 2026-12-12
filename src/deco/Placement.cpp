#include "Placement.hpp"
#include <algorithm>
#include <iterator>
#include <fmt/format.h>
#include <matjson.hpp>

using namespace geode::prelude;

namespace autodeco {

std::string shiftObjectString(std::string const& objects, float dx, float dy) {
    std::string out;
    out.reserve(objects.size() + 64);
    size_t pos = 0;
    while (pos < objects.size()) {
        size_t end = objects.find(';', pos);
        if (end == std::string::npos) end = objects.size();
        std::string obj = objects.substr(pos, end - pos);
        pos = end + 1;
        if (obj.empty()) continue;

        // fields are key,value,key,value,...
        std::vector<std::string> f;
        size_t p = 0;
        while (true) {
            size_t c = obj.find(',', p);
            if (c == std::string::npos) { f.push_back(obj.substr(p)); break; }
            f.push_back(obj.substr(p, c - p));
            p = c + 1;
        }
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            if (f[i] == "2") f[i + 1] = fmt::format("{:.2f}", std::strtof(f[i + 1].c_str(), nullptr) + dx);
            else if (f[i] == "3") f[i + 1] = fmt::format("{:.2f}", std::strtof(f[i + 1].c_str(), nullptr) + dy);
        }
        for (size_t i = 0; i < f.size(); ++i) {
            if (i) out += ',';
            out += f[i];
        }
        out += ';';
    }
    return out;
}

size_t createObjectsAbsolute(EditorUI* ui, std::string const& str, bool selectAfter) {
    auto* lel = ui ? ui->m_editorLayer : LevelEditorLayer::get();
    if (!lel || str.empty()) return 0;

    auto* created = lel->createObjectsFromString(str, true, true);
    if (!created || created->count() == 0) return 0;

    if (auto* undoObj = UndoObject::createWithArray(created, UndoCommand::Paste)) {
        lel->addToUndoList(undoObj, false);
    }
    lel->updateObjectColors(created);
    if (ui) {
        ui->deselectAll();
        if (selectAfter && created->count() <= 3000) ui->selectObjects(created, true);
        ui->updateButtons();
    }
    return created->count();
}

size_t placeObjectsAtView(EditorUI* ui, std::string const& relativeObjects, bool selectAfter) {
    auto* lel = ui ? ui->m_editorLayer : LevelEditorLayer::get();
    if (!lel || !lel->m_objectLayer || relativeObjects.empty()) return 0;

    auto win = CCDirector::get()->getWinSize();
    auto center = lel->m_objectLayer->convertToNodeSpace({win.width * 0.5f, win.height * 0.5f});
    return createObjectsAbsolute(ui, shiftObjectString(relativeObjects, center.x, std::max(center.y, 60.f)), selectAfter);
}

int maxObjectLimit() {
    return Mod::get()->getSavedValue<int>("obj-limit", 60000);
}

void cycleMaxObjectLimit() {
    static constexpr int LIMITS[] = {5000, 20000, 60000, 150000, 500000};
    int cur = maxObjectLimit();
    int next = LIMITS[0];
    for (size_t i = 0; i < std::size(LIMITS); ++i) {
        if (LIMITS[i] == cur) { next = LIMITS[(i + 1) % std::size(LIMITS)]; break; }
    }
    Mod::get()->setSavedValue<int>("obj-limit", next);
}

std::string maxObjectLimitText() {
    return fmt::format("Limit: {}k", maxObjectLimit() / 1000);
}

std::vector<HistoryEntry> loadHistory() {
    std::vector<HistoryEntry> out;
    auto v = Mod::get()->getSavedValue<matjson::Value>("history", matjson::Value::array());
    auto arr = v.asArray();
    if (!arr) return out;
    for (auto const& e : arr.unwrap()) {
        HistoryEntry h;
        h.label = e["label"].asString().unwrapOr("");
        h.count = static_cast<size_t>(e["count"].asInt().unwrapOr(0));
        h.data = e["data"].asString().unwrapOr("");
        if (!h.data.empty()) out.push_back(std::move(h));
    }
    return out;
}

static void saveHistory(std::vector<HistoryEntry> const& list) {
    std::vector<matjson::Value> arr;
    for (auto const& h : list) {
        matjson::Value e = matjson::Value::object();
        e["label"] = h.label;
        e["count"] = static_cast<int>(h.count);
        e["data"] = h.data;
        arr.push_back(e);
    }
    Mod::get()->setSavedValue("history", matjson::Value(arr));
}

void addHistory(HistoryEntry entry) {
    if (entry.data.size() > 800000) return; // too large to keep
    auto list = loadHistory();
    list.insert(list.begin(), std::move(entry));
    if (list.size() > 8) list.resize(8);
    saveHistory(list);
}

void removeHistory(size_t index) {
    auto list = loadHistory();
    if (index < list.size()) list.erase(list.begin() + index);
    saveHistory(list);
}

} // namespace autodeco
