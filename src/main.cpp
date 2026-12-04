#include <Geode/Geode.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cmath>
#include <string>

using namespace geode::prelude;

// ==========================================
// THE MAP - LEVEL DATA
// ==========================================

static constexpr int LEVEL_IDS[] = {
    113408413,
    110670590,
    97813537,
    100205827,
    97459884,
    98007085,
    128512953
};

static std::string saveKey(int level) {
    return "completed-" + std::to_string(level);
}

static bool completed(int level) {
    return Mod::get()->getSavedValue<bool>(
        saveKey(level), false
    );
}

static bool unlocked(int level) {
    return level == 1 || completed(level - 1);
}

// ==========================================
// OPEN ONLINE LEVEL
// ==========================================

static void openLevel(int number) {
    if (number < 1 || number > 7)
        return;

    if (!unlocked(number)) {
        FLAlertLayer::create(
            "LEVEL LOCKED",
            "Complete the previous level to unlock this one!",
            "OK"
        )->show();
        return;
    }

    auto level = GJGameLevel::create();

    if (!level) {
        FLAlertLayer::create(
            "ERROR",
            "Could not create the level page.",
            "OK"
        )->show();
        return;
    }

    level->m_levelID = LEVEL_IDS[number - 1];
    level->m_levelType = GJLevelType::SearchResult;
    level->m_levelNotDownloaded = true;

    GameLevelManager::sharedState()->gotoLevelPage(level);
}

// ==========================================
// FORWARD DECLARATION
// ==========================================

class MapImageLayer;

// ==========================================
// BLACK TRANSITION
// ==========================================

class BlackTransitionLayer : public CCLayerColor {
    CCNode* m_parent = nullptr;
    MapImageLayer* m_closeMap = nullptr;
    bool m_openMap = false;

public:
    bool init(CCNode*, bool, MapImageLayer*);

    static BlackTransitionLayer* create(
        CCNode*,
        bool,
        MapImageLayer* = nullptr
    );

    void start();
    void onBlack();
    void onFinish();
};

// ==========================================
// MAP IMAGE LAYER
// ==========================================

class MapImageLayer : public CCLayerColor {
    CCSprite* m_image = nullptr;
    CCSprite* m_gold = nullptr;

    CCMenuItemSpriteExtra* m_closeButton = nullptr;
    CCMenu* m_levelMenu = nullptr;

    CCPoint m_last;
    bool m_dragging = false;

    // ======================================
    // ADD LEVEL BUTTON
    // ======================================

    void addLevel(
        int number,
        CCPoint position,
        bool tower = false
    ) {
        const char* filename = tower
            ? "Tower.png"
            : "level.png";

        auto sprite = CCSprite::create(
            tower ? "Tower.png"_spr : "level.png"_spr
        );

        if (!sprite) {
            log::error(
                "THE MAP: Could not load {}",
                filename
            );
            return;
        }

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(MapImageLayer::onLevel)
        );

        if (!button) {
            log::error(
                "THE MAP: Could not create button {}",
                number
            );
            return;
        }

        button->setTag(number);
        button->setPosition(position);

        // Compensate for the map's zoom.
        // This keeps the buttons at a readable size.
        button->setScaleX(1.f / m_image->getScaleX());
        button->setScaleY(1.f / m_image->getScaleY());

        m_levelMenu->addChild(button);

        log::info(
            "THE MAP: Added level {}",
            number
        );
    }

public:

    // ======================================
    // INITIALIZATION
    // ======================================

    bool init() override {
        if (!CCLayerColor::initWithColor({0, 0, 0, 255}))
            return false;

        auto win = CCDirector::sharedDirector()->getWinSize();

        // MAP IMAGE

        m_image = CCSprite::create("map.png"_spr);

        if (!m_image) {
            log::error("THE MAP: map.png could not be loaded");
            return false;
        }

        auto size = m_image->getContentSize();

        m_image->setPosition({
            win.width * 1.225f,
            win.height * 0.615f
        });

        constexpr float zoom = 2.45f;

        m_image->setScaleX(
            (win.width / size.width) * zoom
        );

        m_image->setScaleY(
            (win.height / size.height) * zoom
        );

        addChild(m_image);

        // GOLD LOGO

        m_gold = CCSprite::create(
            "gold - the map.png"_spr
        );

        if (m_gold) {
            m_gold->setScale(0.5f);

            m_gold->setPosition({
                win.width / 2,
                win.height - 20
            });

            addChild(m_gold, 50);
        }

        // LEVEL MENU

        m_levelMenu = CCMenu::create();
        m_levelMenu->setPosition(CCPointZero);

        m_image->addChild(m_levelMenu, 100);

        // ==================================
        // ICE REGION - LEVELS 1 TO 6
        // ==================================

        addLevel(1, {-235, -65});
        addLevel(2, {-190, -35});
        addLevel(3, {-155, -75});
        addLevel(4, {-115, -35});
        addLevel(5, {-205, 15});
        addLevel(6, {-145, 35});

        // FIRST TOWER - LEVEL 7

        addLevel(7, {-100, 80}, true);

        // CLOSE BUTTON

        auto closeSprite =
            CCSprite::createWithSpriteFrameName(
                "GJ_closeBtn_001.png"
            );

        if (!closeSprite)
            return false;

        m_closeButton = CCMenuItemSpriteExtra::create(
            closeSprite,
            this,
            menu_selector(MapImageLayer::onClose)
        );

        auto closeMenu = CCMenu::create(
            m_closeButton,
            nullptr
        );

        closeMenu->setPosition(CCPointZero);

        m_closeButton->setPosition({
            win.width - 25,
            win.height - 25
        });

        addChild(closeMenu, 100);

        setTouchEnabled(true);
        setKeypadEnabled(true);

        log::info("THE MAP: Map initialized");

        return true;
    }

    // ======================================
    // CREATE
    // ======================================

    static MapImageLayer* create() {
        auto ret = new MapImageLayer();

        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }

        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    // ======================================
    // LEVEL CLICK
    // ======================================

    void onLevel(CCObject* sender) {
        auto button = static_cast<CCNode*>(sender);
        openLevel(button->getTag());
    }

    // ======================================
    // CLOSE MAP
    // ======================================

    void onClose(CCObject*) {
        auto parent = getParent();

        if (!parent)
            return;

        auto transition =
            BlackTransitionLayer::create(
                parent,
                false,
                this
            );

        if (transition) {
            parent->addChild(transition, 20000);
            transition->start();
        }
    }

    // ======================================
    // TOUCH REGISTRATION
    // ======================================

    void registerWithTouchDispatcher() override {
        CCDirector::sharedDirector()
            ->getTouchDispatcher()
            ->addTargetedDelegate(
                this,
                -500,
                true
            );
    }

    // ======================================
    // TOUCH BEGAN
    // ======================================

    bool ccTouchBegan(
        CCTouch* touch,
        CCEvent*
    ) override {
        auto world = touch->getLocation();

        // Do not drag when touching close button.

        auto closePos = convertToNodeSpace(world);

        if (
            m_closeButton &&
            m_closeButton->boundingBox().containsPoint(closePos)
        ) {
            return false;
        }

        // Do not drag when touching a level button.

        auto menuPos =
            m_levelMenu->convertToNodeSpace(world);

        for (
            auto child :
            CCArrayExt<CCNode*>(m_levelMenu->getChildren())
        ) {
            if (child->boundingBox().containsPoint(menuPos)) {
                return false;
            }
        }

        // Start map dragging.

        auto pos = convertToNodeSpace(world);

        m_dragging =
            m_image->boundingBox().containsPoint(pos);

        if (m_dragging)
            m_last = pos;

        return true;
    }

    // ======================================
    // TOUCH ENDED
    // ======================================

    void ccTouchEnded(
        CCTouch*,
        CCEvent*
    ) override {
        m_dragging = false;
    }

    // ======================================
    // TOUCH CANCELLED
    // ======================================

    void ccTouchCancelled(
        CCTouch*,
        CCEvent*
    ) override {
        m_dragging = false;
    }

    // ======================================
    // TOUCH MOVED
    // ======================================

    void ccTouchMoved(
        CCTouch* touch,
        CCEvent*
    ) override {
        if (!m_dragging)
            return;

        auto pos =
            convertToNodeSpace(touch->getLocation());

        auto delta = pos - m_last;

        auto newPos =
            m_image->getPosition() + delta;

        auto size = m_image->getContentSize();
        auto anchor = m_image->getAnchorPoint();

        auto win =
            CCDirector::sharedDirector()->getWinSize();

        float width =
            size.width * m_image->getScaleX();

        float height =
            size.height * m_image->getScaleY();

        float minX =
            win.width - width * (1.f - anchor.x);

        float maxX =
            width * anchor.x;

        float minY =
            win.height - height * (1.f - anchor.y);

        float maxY =
            height * anchor.y;

        newPos.x = fmaxf(
            minX,
            fminf(maxX, newPos.x)
        );

        newPos.y = fmaxf(
            minY,
            fminf(maxY, newPos.y)
        );

        m_image->setPosition(newPos);

        m_last = pos;
    }

    // ======================================
    // ANDROID BACK BUTTON
    // ======================================

    void keyBackClicked() override {
        onClose(nullptr);
    }

    // ======================================
    // CLEANUP
    // ======================================

    void onExit() override {
        CCDirector::sharedDirector()
            ->getTouchDispatcher()
            ->removeDelegate(this);

        CCLayerColor::onExit();
    }
};

// ==========================================
// TRANSITION IMPLEMENTATION
// ==========================================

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
    runAction(
        CCSequence::create(
            CCFadeTo::create(0.15f, 255),

            CCCallFunc::create(
                this,
                callfunc_selector(
                    BlackTransitionLayer::onBlack
                )
            ),

            CCFadeTo::create(0.15f, 0),

            CCCallFunc::create(
                this,
                callfunc_selector(
                    BlackTransitionLayer::onFinish
                )
            ),

            nullptr
        )
    );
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

// ==========================================
// CREATOR LAYER
// ==========================================

class $modify(TMCreatorLayer, CreatorLayer) {
    bool init() override {
        if (!CreatorLayer::init())
            return false;

        auto menu = static_cast<CCMenu*>(
            getChildByID("creator-buttons-menu")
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
            CCSprite::createWithSpriteFrameName(
                "GJ_mapBtn_001.png"
            );

        if (!sprite)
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
        auto transition =
            BlackTransitionLayer::create(this, true);

        if (transition) {
            addChild(transition, 20000);
            transition->start();
        }
    }
};

// ==========================================
// LEVEL COMPLETION SAVE
// ==========================================

class $modify(TMPlayLayer, PlayLayer) {
    void levelComplete() {
        if (m_level) {
            int id = m_level->m_levelID;

            for (int i = 0; i < 7; i++) {
                if (id == LEVEL_IDS[i]) {
                    Mod::get()->setSavedValue<bool>(
                        saveKey(i + 1),
                        true
                    );

                    log::info(
                        "THE MAP: Level {} completed",
                        i + 1
                    );

                    break;
                }
            }
        }

        PlayLayer::levelComplete();
    }
};
