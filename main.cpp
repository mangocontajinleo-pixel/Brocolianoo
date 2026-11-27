#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(MiMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        // Menu de botones de la parte inferior
        auto menu = this->getChildByID("bottom-menu");
        if (!menu) return true;

        auto boton = CCMenuItemSpriteExtra::create(
            CCSprite::createWithSpriteFrameName("GJ_likeBtn_001.png"),
            this,
            menu_selector(MiMenuLayer::alPresionar)
        );
        boton->setID("mi-boton"_spr);

        menu->addChild(boton);
        menu->updateLayout();

        return true;
    }

    void alPresionar(CCObject*) {
        // La fuente del juego no muestra acentos, por eso "boton"
        FLAlertLayer::create(
            "Aviso",
            "Presionaste el boton",
            "OK"
        )->show();
    }
};
