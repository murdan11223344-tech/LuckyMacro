
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

using namespace geode::prelude;

namespace {

    using Clock = std::chrono::steady_clock;

    enum class MacroState {
        Idle,
        Recording,
        ReplayPending,
        Replaying
    };

    struct InputEvent {
        int64_t timeMs;
        int button;
        bool pressed;
    };

    PlayLayer* g_currentPlayLayer = nullptr;

    MacroState g_state = MacroState::Idle;

    std::vector<InputEvent> g_events;
    std::vector<int> g_heldButtons;

    Clock::time_point g_recordStart;
    Clock::time_point g_replayStart;

    size_t g_replayIndex = 0;

    bool g_timelineStarted = false;
    bool g_injectedInput = false;

    int64_t elapsedMs(Clock::time_point start) {
        return std::chrono::duration_cast<
            std::chrono::milliseconds
        >(Clock::now() - start).count();
    }

    void startRecording() {
        g_events.clear();
        g_heldButtons.clear();

        g_state = MacroState::Recording;
        g_timelineStarted = false;
        g_replayIndex = 0;

        log::info("LuckyMacro: Recording started.");
    }

    void recordInput(PlayerButton button, bool pressed) {
        if (g_state != MacroState::Recording || g_injectedInput)
            return;

        if (!g_timelineStarted) {
            g_recordStart = Clock::now();
            g_timelineStarted = true;
        }

        g_events.push_back({
            elapsedMs(g_recordStart),
            static_cast<int>(button),
            pressed
        });
    }

    void startReplay() {
        if (g_events.empty()) {
            startRecording();
            return;
        }

        g_state = MacroState::Replaying;
        g_replayStart = Clock::now();
        g_replayIndex = 0;
        g_heldButtons.clear();

        log::info(
            "LuckyMacro: Replay started. Events: {}",
            g_events.size()
        );
    }

    void updateHeldButtons(int button, bool pressed) {
        auto it = std::find(
            g_heldButtons.begin(),
            g_heldButtons.end(),
            button
        );

        if (pressed) {
            if (it == g_heldButtons.end())
                g_heldButtons.push_back(button);
        }
        else {
            if (it != g_heldButtons.end())
                g_heldButtons.erase(it);
        }
    }

    void releaseHeldButtons(PlayerObject* player) {
        if (!player) return;

        g_injectedInput = true;

        for (int button : g_heldButtons) {
            player->releaseButton(
                static_cast<PlayerButton>(button)
            );
        }

        g_injectedInput = false;
        g_heldButtons.clear();
    }

}

// --------------------------------------------------
// PLAY LAYER
// --------------------------------------------------

class $modify(LuckyMacroPlayLayer, PlayLayer) {

    bool init(GJGameLevel* level, bool dontCreateObjects) {

        if (!PlayLayer::init(level, dontCreateObjects))
            return false;

        g_currentPlayLayer = this;

        startRecording();

        log::info("LuckyMacro: Level initialized.");

        return true;
    }

    void resetLevel() {

        PlayLayer::resetLevel();

        if (g_state == MacroState::ReplayPending) {
            startReplay();
        }
        else if (
            g_state == MacroState::Recording &&
            !g_events.empty()
        ) {
            startReplay();
        }
    }

    void onQuit() {

        if (g_currentPlayLayer == this)
            g_currentPlayLayer = nullptr;

        g_state = MacroState::Idle;

        g_events.clear();
        g_heldButtons.clear();

        g_replayIndex = 0;
        g_timelineStarted = false;

        PlayLayer::onQuit();
    }

};

// --------------------------------------------------
// PLAYER OBJECT
// --------------------------------------------------

class $modify(LuckyMacroPlayer, PlayerObject) {

    bool pushButton(PlayerButton button) {

        bool result = PlayerObject::pushButton(button);

        auto* layer = g_currentPlayLayer;

        if (
            layer &&
            layer->m_player1 == this &&
            !g_injectedInput
        ) {
            recordInput(button, true);
        }

        return result;
    }

    bool releaseButton(PlayerButton button) {

        bool result = PlayerObject::releaseButton(button);

        auto* layer = g_currentPlayLayer;

        if (
            layer &&
            layer->m_player1 == this &&
            !g_injectedInput
        ) {
            recordInput(button, false);
        }

        return result;
    }

    void update(float dt) {

        PlayerObject::update(dt);

        auto* mod = Mod::get();
        auto* layer = g_currentPlayLayer;

        if (!mod->getSettingValue<bool>("enabled")) {
            if (layer && layer->m_player1 == this)
                releaseHeldButtons(this);

            return;
        }

        if (
            !layer ||
            layer->m_isPaused ||
            layer->m_player1 != this
        ) {
            return;
        }

        // Detect death and prepare the next replay.
        if (this->m_isDead) {

            if (
                g_state == MacroState::Recording ||
                g_state == MacroState::Replaying
            ) {
                g_state = MacroState::ReplayPending;

                log::info("LuckyMacro: Attempt ended.");
            }

            return;
        }

        // Replay recorded inputs.
        if (g_state != MacroState::Replaying)
            return;

        int64_t currentTime = elapsedMs(g_replayStart);

        while (
            g_replayIndex < g_events.size() &&
            g_events[g_replayIndex].timeMs <= currentTime
        ) {

            const auto& event = g_events[g_replayIndex];

            auto button = static_cast<PlayerButton>(
                event.button
            );

            g_injectedInput = true;

            if (event.pressed) {
                this->pushButton(button);
            }
            else {
                this->releaseButton(button);
            }

            g_injectedInput = false;

            updateHeldButtons(
                event.button,
                event.pressed
            );

            g_replayIndex++;
        }
    }

};

// --------------------------------------------------
// MOD LOADED
// --------------------------------------------------

$on_mod(Loaded) {

    log::info("================================");
    log::info("LuckyMacro loaded!");
    log::info("Mode: Record & Replay");
    log::info("Input recording: Enabled");
    log::info("Input replay: Enabled");
    log::info("================================");

}
