#include <Geode/Geode.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <cmath>

using namespace geode::prelude;

class MapImageLayer;

class BlackTransitionLayer : public CCLayerColor {
    CCNode* m_parent = nullptr;
    MapImageLayer* m_closeMap = nullptr;
    bool m_openMap = false;

public:
    bool init(CCNode* parent, bool openMap, MapImageLayer* closeMap);

    static BlackTransitionLayer* create(
        CCNode* parent,
        bool openMap,
        MapImageLayer* closeMap = nullptr
    );

    void start();
    void onBlack();
    void onFinish();
};

class MapImageLayer : public CCLayerColor {
    CCSprite* m_image = nullptr;
    CCSprite* m_gold = nullptr;
    CCMenuItemSpriteExtra* m_closeButton = nullptr;

    CCSprite* m_coins[4] = {};
    bool m_coinCollected[4] = {};

    CCPoint m_last;
    bool m_dragging = false;
    int m_touchedCoin = -1;

    void setupCoins() {
        auto size = m_image->getContentSize();

        CCPoint positions[4] = {
            {size.width * 0.12f, size.height * 0.25f},
            {size.width * 0.38f, size.height * 0.82f},
            {size.width * 0.68f, size.height * 0.20f},
            {size.width * 0.90f, size.height * 0.75f}
        };

        for (int i = 0; i < 4; i++) {
            std::string key =
                "the_map_hidden_coin_" + std::to_string(i + 1);

            m_coinCollected[i] =
                Mod::get()->getSavedValue<bool>(key, false);

            if (m_coinCollected[i])
                continue;

            auto coin = CCSprite::create("coin.png"_spr);

            if (!coin)
                continue;

            coin->setScale(0.06f);
            coin->setPosition(positions[i]);

            m_image->addChild(coin, 20);
            m_coins[i] = coin;
        }
    }

    void collectCoin(int index) {
        if (index < 0 || index >= 4)
            return;

        if (m_coinCollected[index])
            return;

        m_coinCollected[index] = true;

        std::string key =
            "the_map_hidden_coin_" + std::to_string(index + 1);

        Mod::get()->setSavedValue<bool>(key, true);

        // Só concede 1 Secret Coin quando as quatro forem coletadas.
        bool allCollected = true;

        for (int i = 0; i < 4; i++) {
            if (!m_coinCollected[i]) {
                allCollected = false;
                break;
            }
        }

        if (allCollected &&
            !Mod::get()->getSavedValue<bool>(
                "the_map_hidden_coins_rewarded", false
            )) {
            Mod::get()->setSavedValue<bool>(
                "the_map_hidden_coins_rewarded", true
            );

            GameStatsManager::sharedState()->incrementStat("8", 1);
            log::info("THE MAP: All 4 hidden coins collected! Reward: 1 Secret Coin.");
        }

        if (m_coins[index]) {
            m_coins[index]->removeFromParentAndCleanup(true);
            m_coins[index] = nullptr;
        }

        FMODAudioEngine::sharedEngine()->playEffect(
            "coin.ogg"_spr
        );

        log::info("THE MAP: Hidden coin {} collected!", index + 1);
    }

public:
    bool init() override {
        if (!CCLayerColor::initWithColor({0, 0, 0, 255}))
            return false;

        auto win = CCDirector::sharedDirector()->getWinSize();

        m_image = CCSprite::create("map.png"_spr);

        if (!m_image)
            return false;

        auto size = m_image->getContentSize();

        m_image->setPosition({
            win.width * 1.225f,
            win.height * 0.615f
        });

        constexpr float zoom = 2.45f;

        m_image->setScaleX((win.width / size.width) * zoom);
        m_image->setScaleY((win.height / size.height) * zoom);

        addChild(m_image);

        setupCoins();

        m_gold = CCSprite::create("gold - the map.png"_spr);

        if (m_gold) {
            m_gold->setScale(0.5f);
            m_gold->setPosition({
                win.width / 2,
                win.height - 20
            });

            addChild(m_gold, 50);
        }

        auto closeSprite =
            CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");

        if (!closeSprite)
            return false;

        m_closeButton = CCMenuItemSpriteExtra::create(
            closeSprite,
            this,
            menu_selector(MapImageLayer::onClose)
        );

        auto menu = CCMenu::create(m_closeButton, nullptr);
        menu->setPosition(CCPointZero);

        m_closeButton->setPosition({
            win.width - 25,
            win.height - 25
        });

        addChild(menu, 100);

        setTouchEnabled(true);
        setKeypadEnabled(true);

        return true;
    }

    static MapImageLayer* create() {
        auto ret = new MapImageLayer();

        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }

        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void onClose(CCObject*) {
        auto parent = getParent();

        if (parent) {
            auto transition =
                BlackTransitionLayer::create(parent, false, this);

            if (transition) {
                parent->addChild(transition, 20000);
                transition->start();
            }
        }
    }

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()->getTouchDispatcher()
            ->addTargetedDelegate(this, -500, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        auto pos = convertToNodeSpace(touch->getLocation());

        if (m_closeButton &&
            m_closeButton->boundingBox().containsPoint(pos))
            return false;

        m_touchedCoin = -1;

        if (m_image->boundingBox().containsPoint(pos)) {
            auto imagePos =
                m_image->convertToNodeSpace(touch->getLocation());

            for (int i = 0; i < 4; i++) {
                if (m_coins[i] &&
                    m_coins[i]->boundingBox().containsPoint(imagePos)) {
                    m_touchedCoin = i;
                    m_dragging = false;
                    return true;
                }
            }
        }

        m_dragging = m_image->boundingBox().containsPoint(pos);

        if (m_dragging)
            m_last = pos;

        return true;
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (m_touchedCoin >= 0) {
            auto imagePos =
                m_image->convertToNodeSpace(touch->getLocation());

            int index = m_touchedCoin;

            if (m_coins[index] &&
                m_coins[index]->boundingBox().containsPoint(imagePos)) {
                collectCoin(index);
            }
        }

        m_touchedCoin = -1;
        m_dragging = false;
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_touchedCoin = -1;
        m_dragging = false;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging)
            return;

        auto pos = convertToNodeSpace(touch->getLocation());
        auto delta = pos - m_last;
        auto newPos = m_image->getPosition() + delta;

        auto size = m_image->getContentSize();
        auto anchor = m_image->getAnchorPoint();
        auto win = CCDirector::sharedDirector()->getWinSize();

        float width = size.width * m_image->getScaleX();
        float height = size.height * m_image->getScaleY();

        float minX = win.width - width * (1.0f - anchor.x);
        float maxX = width * anchor.x;
        float minY = win.height - height * (1.0f - anchor.y);
        float maxY = height * anchor.y;

        newPos.x = fmaxf(minX, fminf(maxX, newPos.x));
        newPos.y = fmaxf(minY, fminf(maxY, newPos.y));

        m_image->setPosition(newPos);
        m_last = pos;
    }

    void keyBackClicked() override {
        onClose(nullptr);
    }

    void onExit() override {
        CCDirector::sharedDirector()->getTouchDispatcher()
            ->removeDelegate(this);

        CCLayerColor::onExit();
    }
};

bool BlackTransitionLayer::init(
    CCNode* parent,
    bool openMap,
    MapImageLayer* closeMap
) {
    if (!CCLayerColor::initWithColor({0, 0, 0, 255}))
        return false;

    m_parent = parent;
    m_openMap = openMap;
    m_closeMap = closeMap;

    setOpacity(0);
    return true;
}

BlackTransitionLayer* BlackTransitionLayer::create(
    CCNode* parent,
    bool openMap,
    MapImageLayer* closeMap
) {
    auto ret = new BlackTransitionLayer();

    if (ret && ret->init(parent, openMap, closeMap)) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

void BlackTransitionLayer::start() {
    runAction(CCSequence::create(
        CCFadeTo::create(0.15f, 255),
        CCCallFunc::create(
            this,
            callfunc_selector(BlackTransitionLayer::onBlack)
        ),
        CCFadeTo::create(0.15f, 0),
        CCCallFunc::create(
            this,
            callfunc_selector(BlackTransitionLayer::onFinish)
        ),
        nullptr
    ));
}

void BlackTransitionLayer::onBlack() {
    if (m_openMap && m_parent) {
        auto map = MapImageLayer::create();

        if (map)
            m_parent->addChild(map, 10000);
    }

    if (!m_openMap && m_closeMap) {
        m_closeMap->removeFromParentAndCleanup(true);
        m_closeMap = nullptr;
    }
}

void BlackTransitionLayer::onFinish() {
    removeFromParentAndCleanup(true);
}

class $modify(TMCreatorLayer, CreatorLayer) {
    bool init() override {
        if (!CreatorLayer::init())
            return false;

        auto menu = static_cast<CCMenu*>(
            this->getChildByID("creator-buttons-menu")
        );

        if (!menu)
            return true;

        auto mapBtn = static_cast<CCMenuItemSpriteExtra*>(
            menu->getChildByID("map-button")
        );

        if (!mapBtn)
            return true;

        mapBtn->setVisible(false);

        auto sprite =
            CCSprite::create("GJ_mapBtn_001.png"_spr);

        if (!sprite)
            return true;

        sprite->setScale(0.80f);
        sprite->setColor(ccc3(255, 255, 255));
        sprite->setOpacity(255);
        sprite->setCascadeColorEnabled(false);
        sprite->setCascadeOpacityEnabled(false);

        auto newButton = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(TMCreatorLayer::onAdventureMap)
        );

        newButton->setID("the-map-button");
        newButton->setPosition(mapBtn->getPosition());
        newButton->setColor(ccc3(255, 255, 255));
        newButton->setOpacity(255);

        menu->addChild(newButton);

        return true;

        sprite->setScale(0.80f);

        auto newButton = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(TMCreatorLayer::onAdventureMap)
        );

        newButton->setID("the-map-button");
        newButton->setPosition(mapBtn->getPosition());

        menu->addChild(newButton);

        return true;
    }

    void onAdventureMap(CCObject*) {
        auto transition = BlackTransitionLayer::create(this, true);

        if (transition) {
            addChild(transition, 20000);
            transition->start();
        }
    }
};
