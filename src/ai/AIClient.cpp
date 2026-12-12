#include "AIClient.hpp"
#include <algorithm>
#include <fmt/format.h>
#include <matjson.hpp>

using namespace geode::prelude;

namespace autodeco {

AIConfig AIConfig::loadFromSettings() {
    AIConfig cfg;
    auto* mod = Mod::get();
    cfg.provider = mod->getSettingValue<std::string>("ai-provider");
    cfg.apiKey = mod->getSettingValue<std::string>("api-key");
    cfg.model = mod->getSettingValue<std::string>("api-model");
    cfg.customEndpoint = mod->getSettingValue<std::string>("custom-endpoint");
    if (cfg.model.empty()) {
        cfg.model = (cfg.provider == "Gemini") ? "gemini-2.5-flash" : "gpt-4o-mini";
    }
    return cfg;
}

void AIConfig::saveToSettings() const {
    auto* mod = Mod::get();
    mod->setSettingValue("ai-provider", provider);
    mod->setSettingValue("api-key", apiKey);
    mod->setSettingValue("api-model", model);
    mod->setSettingValue("custom-endpoint", customEndpoint);
}

namespace {
std::string stripCodeFences(std::string const& s) {
    auto firstBrace = s.find('{');
    auto lastBrace = s.rfind('}');
    if (firstBrace != std::string::npos && lastBrace != std::string::npos && lastBrace > firstBrace) {
        return s.substr(firstBrace, lastBrace - firstBrace + 1);
    }
    return s;
}

cocos2d::ccColor3B parseRGBArray(matjson::Value const& val, cocos2d::ccColor3B fallback) {
    if (!val.isArray()) return fallback;
    auto arrRes = val.asArray();
    if (!arrRes) return fallback;
    auto const& arr = arrRes.unwrap();
    if (arr.size() < 3) return fallback;
    int r = std::clamp<int>(static_cast<int>(arr[0].asInt().unwrapOr(fallback.r)), 0, 255);
    int g = std::clamp<int>(static_cast<int>(arr[1].asInt().unwrapOr(fallback.g)), 0, 255);
    int b = std::clamp<int>(static_cast<int>(arr[2].asInt().unwrapOr(fallback.b)), 0, 255);
    return {
        static_cast<GLubyte>(r),
        static_cast<GLubyte>(g),
        static_cast<GLubyte>(b)
    };
}

std::string buildSystemPrompt(StylePreset const& preset, DecoOptions const& options) {
    return fmt::format(
        "You are an expert Geometry Dash 2.2 level decorator AI. "
        "Given a level layout summary JSON (30 units = 1 grid block), design a cohesive decoration plan for style '{}' ({}). "
        "User extra request: '{}'. "
        "Respond ONLY with valid JSON (no markdown, no explanation) matching this schema:\n"
        "{{\n"
        "  \"themeSummary\": \"short 5-10 word summary\",\n"
        "  \"densityMultiplier\": 1.0,\n"
        "  \"glowIntensity\": 1.0,\n"
        "  \"palette\": {{\n"
        "    \"primary\": [R,G,B],\n"
        "    \"secondary\": [R,G,B],\n"
        "    \"outline\": [R,G,B],\n"
        "    \"glow\": [R,G,B],\n"
        "    \"accent\": [R,G,B]\n"
        "  }},\n"
        "  \"extraObjects\": [\n"
        "    {{\"kind\":\"glow|star|gear|orb|line\",\"x\":0,\"y\":0,\"scale\":1.0,\"rotation\":0,\"colorSlot\":3,\"zLayer\":-3}}\n"
        "  ]\n"
        "}}\n"
        "Keep extraObjects between 8 and 32 items placed artistically around platforms and air gaps within the layout bounds. "
        "colorSlot: 0=primary, 1=secondary, 2=outline, 3=glow, 4=accent. zLayer: -5(B5),-3(B4),-1(B3),3(B1),5(T1).",
        preset.displayName,
        preset.subtitle,
        options.customPrompt.empty() ? "follow chosen preset cleanly" : options.customPrompt
    );
}
} // namespace

std::optional<AIDecoPlan> AIClient::parsePlanJson(std::string const& rawText, StylePreset const& basePreset) {
    std::string clean = stripCodeFences(rawText);
    auto parsed = matjson::parse(clean);
    if (!parsed) return std::nullopt;

    matjson::Value root = parsed.unwrap();
    if (!root.isObject()) return std::nullopt;

    AIDecoPlan plan;
    plan.palette = basePreset.palette;
    plan.themeSummary = root["themeSummary"].asString().unwrapOr(basePreset.displayName);
    plan.densityMultiplier = static_cast<float>(root["densityMultiplier"].asDouble().unwrapOr(1.0));
    plan.glowIntensity = static_cast<float>(root["glowIntensity"].asDouble().unwrapOr(1.0));

    if (root.contains("palette") && root["palette"].isObject()) {
        auto const& p = root["palette"];
        plan.hasPaletteOverride = true;
        plan.palette.primaryBlock.color  = parseRGBArray(p["primary"], plan.palette.primaryBlock.color);
        plan.palette.secondaryFill.color = parseRGBArray(p["secondary"], plan.palette.secondaryFill.color);
        plan.palette.outline.color       = parseRGBArray(p["outline"], plan.palette.outline.color);
        plan.palette.glow.color          = parseRGBArray(p["glow"], plan.palette.glow.color);
        plan.palette.accent.color        = parseRGBArray(p["accent"], plan.palette.accent.color);
    }

    if (root.contains("extraObjects") && root["extraObjects"].isArray()) {
        auto arrRes = root["extraObjects"].asArray();
        if (arrRes) {
            size_t limit = std::min<size_t>(arrRes.unwrap().size(), 48);
            for (size_t i = 0; i < limit; ++i) {
                auto const& item = arrRes.unwrap()[i];
                if (!item.isObject()) continue;
                AIPlacedObject obj;
                obj.kind = item["kind"].asString().unwrapOr("glow");
                obj.x = static_cast<float>(item["x"].asDouble().unwrapOr(0.0));
                obj.y = static_cast<float>(item["y"].asDouble().unwrapOr(0.0));
                obj.scale = static_cast<float>(item["scale"].asDouble().unwrapOr(1.0));
                obj.rotation = static_cast<float>(item["rotation"].asDouble().unwrapOr(0.0));
                obj.colorSlot = static_cast<int>(item["colorSlot"].asInt().unwrapOr(3));
                obj.zLayer = static_cast<int>(item["zLayer"].asInt().unwrapOr(-3));
                plan.extraObjects.push_back(std::move(obj));
            }
        }
    }

    return plan;
}

void AIClient::requestDecoPlan(
    AIConfig const& cfg,
    AnalyzedLayout const& layout,
    DecoOptions const& options,
    Callback cb
) {
    if (cfg.apiKey.empty()) {
        cb(std::nullopt, "Chua nhap API Key! Hay mo Config API hoac tat Cloud AI.");
        return;
    }

    auto const& preset = StylePresets::get(options.style);
    std::string sysPrompt = buildSystemPrompt(preset, options);
    std::string layoutSummary = layout.serializeForAI();

    web::WebRequest req;
    req.timeout(asp::Duration::fromSecs(25));
    req.header("Content-Type", "application/json");

    std::string url;
    bool isGemini = (cfg.provider == "Gemini");

    if (isGemini) {
        std::string model = cfg.model.empty() ? "gemini-2.5-flash" : cfg.model;
        url = fmt::format(
            "https://generativelanguage.googleapis.com/v1beta/models/{}:generateContent",
            model
        );
        req.header("x-goog-api-key", cfg.apiKey);

        matjson::Value body = matjson::Value::object();
        matjson::Value sysPart = matjson::Value::object();
        sysPart["text"] = sysPrompt;
        matjson::Value sysInst = matjson::Value::object();
        sysInst["parts"] = std::vector<matjson::Value>{sysPart};
        body["systemInstruction"] = sysInst;

        matjson::Value userPart = matjson::Value::object();
        userPart["text"] = fmt::format("Layout JSON:\n{}", layoutSummary);
        matjson::Value userContent = matjson::Value::object();
        userContent["role"] = "user";
        userContent["parts"] = std::vector<matjson::Value>{userPart};
        body["contents"] = std::vector<matjson::Value>{userContent};

        matjson::Value genCfg = matjson::Value::object();
        genCfg["responseMimeType"] = "application/json";
        genCfg["temperature"] = 0.7;
        body["generationConfig"] = genCfg;

        req.bodyJSON(body);
    } else {
        url = (cfg.provider == "Custom" && !cfg.customEndpoint.empty())
            ? cfg.customEndpoint
            : "https://api.openai.com/v1/chat/completions";
        req.header("Authorization", fmt::format("Bearer {}", cfg.apiKey));

        std::string model = cfg.model.empty() ? "gpt-4o-mini" : cfg.model;
        matjson::Value body = matjson::Value::object();
        body["model"] = model;
        body["temperature"] = 0.7;

        matjson::Value sysMsg = matjson::Value::object();
        sysMsg["role"] = "system";
        sysMsg["content"] = sysPrompt;

        matjson::Value usrMsg = matjson::Value::object();
        usrMsg["role"] = "user";
        usrMsg["content"] = fmt::format("Layout JSON:\n{}", layoutSummary);

        body["messages"] = std::vector<matjson::Value>{sysMsg, usrMsg};
        req.bodyJSON(body);
    }

    m_holder.spawn(
        "autodeco-ai-request",
        req.post(url),
        [cb = std::move(cb), preset, isGemini](web::WebResponse resp) mutable {
            if (!resp.ok()) {
                std::string bodyStr = resp.string().unwrapOr("");
                std::string err = fmt::format(
                    "API loi HTTP {} ({})",
                    resp.code(),
                    bodyStr.empty() ? std::string(resp.errorMessage()) : bodyStr.substr(0, 120)
                );
                cb(std::nullopt, err);
                return;
            }

            auto jsonRes = resp.json();
            if (!jsonRes) {
                cb(std::nullopt, "Phan hoi API khong phai JSON hop le.");
                return;
            }

            matjson::Value root = jsonRes.unwrap();
            std::string modelText;

            if (isGemini) {
                auto cands = root["candidates"].asArray();
                if (cands && !cands.unwrap().empty()) {
                    auto parts = cands.unwrap()[0]["content"]["parts"].asArray();
                    if (parts && !parts.unwrap().empty()) {
                        modelText = parts.unwrap()[0]["text"].asString().unwrapOr("");
                    }
                }
            } else {
                auto choices = root["choices"].asArray();
                if (choices && !choices.unwrap().empty()) {
                    modelText = choices.unwrap()[0]["message"]["content"].asString().unwrapOr("");
                }
            }

            if (modelText.empty()) {
                cb(std::nullopt, "AI tra ve noi dung rong.");
                return;
            }

            auto plan = AIClient::parsePlanJson(modelText, preset);
            if (!plan) {
                cb(std::nullopt, "Khong doc duoc ke hoach deco JSON tu AI.");
                return;
            }

            cb(std::move(plan), "");
        }
    );
}

} // namespace autodeco
