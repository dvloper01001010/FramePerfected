#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

namespace frameperfected {

static void showClickRing(GJBaseGameLayer* layer, PlayerObject* player) {
    if (!layer || !player) return;

    auto* ring = CCDrawNode::create();
    if (!ring) return;

    const ccColor4F ringColor = {1.f, 0.92f, 0.20f, 0.95f};
    ring->drawCircle(
        CCPointZero,
        19.f,
        0.f,
        48,
        false,
        2.5f,
        ringColor
    );

    ring->setPosition(player->getPosition());
    layer->addChild(ring, 999);

    auto* fade = CCFadeOut::create(0.42f);
    auto* remove = CCRemoveSelf::create();
    ring->runAction(CCSequence::create(fade, remove, nullptr));
}

} // namespace frameperfected

class $modify(FramePerfectedInputLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        // Only mark press events. Release events are intentionally ignored.
        if (!down) return;

        auto* player = isPlayer1 ? m_player1 : m_player2;
        if (!player || player->m_isDead) return;

        frameperfected::showClickRing(this, player);
    }
};
