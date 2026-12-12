#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

namespace frameperfected {

static void showClickRing(GJBaseGameLayer* layer, PlayerObject* player) {
    if (!layer || !player) return;

    auto* playerParent = player->getParent();
    if (!playerParent) return;

    // PlayerObject positions are relative to their own parent. Convert through
    // world space before placing the overlay node in GJBaseGameLayer space.
    const CCPoint worldPosition =
        playerParent->convertToWorldSpace(player->getPosition());
    const CCPoint layerPosition =
        layer->convertToNodeSpace(worldPosition);

    auto* ring = CCDrawNode::create();
    if (!ring) return;

    // drawCircle's fill color is transparent; the yellow border makes this
    // a hollow ring rather than a filled disc.
    const ccColor4F transparent = {0.f, 0.f, 0.f, 0.f};
    const ccColor4F ringColor = {1.f, 0.92f, 0.20f, 1.f};
    ring->drawCircle(
        CCPointZero,
        19.f,
        transparent,
        3.f,
        ringColor,
        48
    );

    ring->setPosition(layerPosition);
    layer->addChild(ring, 999);

    auto* fade = CCFadeOut::create(0.42f);
    auto* remove = CCRemoveSelf::create();
    ring->runAction(CCSequence::create(fade, remove, nullptr));
}

} // namespace frameperfected

class $modify(FramePerfectedInputLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (!down) return;

        auto* player = isPlayer1 ? m_player1 : m_player2;
        if (!player || player->m_isDead) return;

        frameperfected::showClickRing(this, player);
    }
};
