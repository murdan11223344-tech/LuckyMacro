#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <algorithm>
#include <chrono>
#include <random>

using namespace geode::prelude;

namespace {
    PlayLayer* g_currentPlayLayer = nullptr;

    std::mt19937& rng() {
        static std::mt19937 engine{ std::random_device{}() };
        return engine;
    }

    int randomInt(int low, int high) {
        return std::uniform_int_distribution<int>(low, high)(rng());
    }

    bool chance(int percent) {
        return randomInt(1, 100) <= std::clamp(percent, 0, 100);
    }

    using Clock = std::chrono::steady_clock;

    struct BotState {
        Clock::time_point nextAction = Clock::now();
        Clock::time_point releaseAt = Clock::now();
        bool holding = false;
        bool hasScheduledAction = false;
    };
}

// Keep our own PlayLayer pointer. In 2.2091, relying on PlayLayer::get() can
// read a misplaced GameManager field in some binding builds.
class $modify(LuckyMacroPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        g_currentPlayLayer = this;
        return true;
    }

    void onQuit() {
        if (g_currentPlayLayer == this) g_currentPlayLayer = nullptr;
        PlayLayer::onQuit();
    }
};

// This prototype deliberately does NOT inspect upcoming level objects.
// It sends probabilistic inputs; it is a test harness, not a true level solver.
class $modify(LuckyMacroPlayer, PlayerObject) {
    struct Fields {
        BotState bot;
    };

    void update(float dt) {
        PlayerObject::update(dt);

        auto* mod = Mod::get();
        auto now = Clock::now();
        auto& state = m_fields->bot;

        // Always release a synthetic hold when disabled or leaving gameplay.
        if (!mod->getSettingValue<bool>("enabled")) {
            if (state.holding) this->releaseButton(PlayerButton::Jump);
            state = BotState{};
            return;
        }

        // Only automate player one in the active level.
        auto* layer = g_currentPlayLayer;
        if (!layer || layer->m_isPaused || layer->m_player1 != this || this->m_isDead) {
            if (state.holding) this->releaseButton(PlayerButton::Jump);
            state.holding = false;
            state.hasScheduledAction = false;
            return;
        }

        if (state.holding && now >= state.releaseAt) {
            this->releaseButton(PlayerButton::Jump);
            state.holding = false;
        }

        if (!state.hasScheduledAction) {
            state.nextAction = now + std::chrono::milliseconds(100);
            state.hasScheduledAction = true;
        }

        if (now < state.nextAction) return;

        int interval = mod->getSettingValue<int>("interval-ms");
        int holdMs = mod->getSettingValue<int>("hold-ms");
        int mistakes = mod->getSettingValue<int>("mistake-rate");

        // Difficulty-like variation: cadence is jittered and mistakes can skip an input.
        // It is not based on the actual level difficulty or obstacle layout.
        int jitter = randomInt(-interval / 4, interval / 4);
        state.nextAction = now + std::chrono::milliseconds(std::max(45, interval + jitter));

        if (chance(mistakes)) return;

        if (!state.holding) {
            this->pushButton(PlayerButton::Jump);
            state.holding = true;
            int holdJitter = randomInt(-holdMs / 3, holdMs / 3);
            state.releaseAt = now + std::chrono::milliseconds(std::max(25, holdMs + holdJitter));
        }
    }
};

$on_mod(Loaded) {
    log::info("LuckyMacro loaded. Experimental random-input mode only; no obstacle solver is included.");
}
