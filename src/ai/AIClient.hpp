#pragma once

#include "../deco/LayoutAnalyzer.hpp"
#include "../deco/StylePresets.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace autodeco {

struct AIConfig {
    std::string provider = "Gemini"; // "Gemini", "OpenAI", "Custom"
    std::string apiKey;
    std::string model = "gemini-2.5-flash";
    std::string customEndpoint = "https://api.openai.com/v1/chat/completions";

    static AIConfig loadFromSettings();
    void saveToSettings() const;
};

class AIClient {
public:
    using Callback = std::function<void(std::optional<AIDecoPlan> plan, std::string errorMsg)>;

    void requestDecoPlan(
        AIConfig const& cfg,
        AnalyzedLayout const& layout,
        DecoOptions const& options,
        Callback cb
    );

    using GridCallback = std::function<void(std::vector<int> keys, int cols, int rows, std::string errorMsg)>;

    /// Asks the model to draw `prompt` as a cols x rows pixel-art grid (packed RGB, -1 = transparent).
    /// `refImage` is an optional PNG/JPG file (raw bytes) used as visual reference.
    void requestObjectGrid(
        AIConfig const& cfg,
        std::string const& prompt,
        std::vector<uint8_t> const& refImage,
        int cols,
        int rows,
        GridCallback cb
    );

    using ChatCallback = std::function<void(std::string reply, std::string errorMsg)>;

    /// Plain text chat. `history` holds (role, text) pairs with role "user" or "assistant".
    void requestChat(
        AIConfig const& cfg,
        std::vector<std::pair<std::string, std::string>> const& history,
        ChatCallback cb
    );

    void cancel() {
        m_holder.cancel();
    }

    bool isPending() const {
        return m_holder.isPending();
    }

    static std::optional<AIDecoPlan> parsePlanJson(std::string const& rawText, StylePreset const& basePreset);

private:
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_holder;
};

} // namespace autodeco
