#pragma once

#include "../deco/LayoutAnalyzer.hpp"
#include "../deco/StylePresets.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <functional>
#include <optional>
#include <string>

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
