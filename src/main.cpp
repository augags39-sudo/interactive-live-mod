#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <ixwebsocket/IXWebSocket.h>
#include <matjson.hpp>
#include <algorithm>
#include <cctype>

using namespace geode::prelude;

static ix::WebSocket g_webSocket;

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    return s;
}

void runAction(PlayLayer* playLayer, std::string const& action) {
    auto speedMult = Mod::get()->getSettingValue<double>("speed-multiplier");

    if (action == "Speed Up") {
        CCDirector::sharedDirector()->getScheduler()->setTimeScale(speedMult);
    } else if (action == "Slow Down") {
        CCDirector::sharedDirector()->getScheduler()->setTimeScale(1.0 / speedMult);
    } else if (action == "Reset Speed") {
        CCDirector::sharedDirector()->getScheduler()->setTimeScale(1.0f);
    } else if (action == "Jump") {
        playLayer->m_player1->pushButton(PlayerButton::Jump);
        playLayer->m_player1->releaseButton(PlayerButton::Jump);
    } else if (action == "Kill Player") {
        playLayer->destroyPlayer(playLayer->m_player1, nullptr);
    } else if (action == "Gravity Flip") {
        playLayer->m_player1->flipGravity(!playLayer->m_player1->m_isUpsideDown, true);
    } else if (action == "Reverse Controls") {
        playLayer->m_player1->reversePlayer(!playLayer->m_player1->m_isGoingLeft);
    }
}

void triggerGiftAction(std::string const& giftName) {
    Loader::get()->queueInMainThread([giftName]() {
        auto* playLayer = PlayLayer::get();
        if (!playLayer || !playLayer->m_player1) return;

        auto mod = Mod::get();
        std::string incoming = toLower(giftName);

        if (incoming == "rose") {
            if (mod->getSettingValue<bool>("rose-enabled")) {
                runAction(playLayer, mod->getSettingValue<std::string>("rose-action"));
            }
            return;
        }

        for (int i = 1; i <= 5; ++i) {
            std::string prefix = "slot" + std::to_string(i);
            bool enabled = mod->getSettingValue<bool>(prefix + "-enabled");
            std::string targetName = toLower(mod->getSettingValue<std::string>(prefix + "-name"));

            if (!targetName.empty() && incoming == targetName) {
                if (enabled) {
                    runAction(playLayer, mod->getSettingValue<std::string>(prefix + "-action"));
                }
                return;
            }
        }

        if (mod->getSettingValue<bool>("other-enabled")) {
            runAction(playLayer, mod->getSettingValue<std::string>("other-action"));
        }
    });
}

void startWebSocket() {
    auto url = Mod::get()->getSettingValue<std::string>("ws-url");
    g_webSocket.stop();
    g_webSocket.setUrl(url);

    g_webSocket.setOnMessageCallback([](const ix::WebSocketMessagePtr& msg) {
        if (msg->type == ix::WebSocketMessageType::Message) {
            auto parsed = matjson::parse(msg->str);
            if (parsed.isOk()) {
                auto root = parsed.unwrap();
                if (root["event"].asString().unwrapOr("") == "gift") {
                    auto giftName = root["data"]["giftName"].asString().unwrapOr("");
                    if (!giftName.empty()) {
                        triggerGiftAction(giftName);
                    }
                }
            }
        }
    });

    g_webSocket.start();
}

$on_mod(Loaded) {
    startWebSocket();
    listenForSettingChanges("ws-url", [](std::string value) {
        startWebSocket();
    });
}

class $modify(TikTokPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        CCDirector::sharedDirector()->getScheduler()->setTimeScale(1.0f);
    }

    void onQuit() {
        CCDirector::sharedDirector()->getScheduler()->setTimeScale(1.0f);
        PlayLayer::onQuit();
    }
};
