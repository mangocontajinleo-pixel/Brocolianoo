#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>

using namespace geode::prelude;

static bool activo(char const* clave) {
    return Mod::get()->getSavedValue<bool>(clave, false);
}

// Velocidad de la camara lenta: de 0.1 (10%) a 0.9 (90%)
static float velocidad() {
    return static_cast<float>(Mod::get()->getSavedValue<double>("velocidad", 0.5));
}

class ModMenu : public Popup {
protected:
    Slider* m_slider = nullptr;
    CCLabelBMFont* m_texto = nullptr;

    bool init() {
        if (!Popup::init(260.f, 210.f)) return false;
        this->setTitle("Mod Menu");
        agregar("Noclip", 45.f, menu_selector(ModMenu::onNoclip), activo("noclip"));
        agregar("Camara lenta", 10.f, menu_selector(ModMenu::onLento), activo("lento"));

        m_texto = CCLabelBMFont::create("", "bigFont.fnt");
        m_texto->setScale(0.45f);
        m_mainLayer->addChildAtPosition(m_texto, Anchor::Center, ccp(0.f, -30.f));

        m_slider = Slider::create(this, menu_selector(ModMenu::onVelocidad), 0.8f);
        m_slider->setValue((velocidad() - 0.1f) / 0.8f);
        m_mainLayer->addChildAtPosition(m_slider, Anchor::Center, ccp(0.f, -62.f));
        actualizarTexto();
        return true;
    }

    void agregar(char const* texto, float y, SEL_MenuHandler accion, bool valor) {
        auto casilla = CCMenuItemToggler::createWithStandardSprites(this, accion, 0.8f);
        casilla->toggle(valor);
        m_buttonMenu->addChildAtPosition(casilla, Anchor::Center, ccp(-80.f, y));

        auto label = CCLabelBMFont::create(texto, "bigFont.fnt");
        label->setScale(0.5f);
        label->setAnchorPoint(ccp(0.f, 0.5f));
        m_mainLayer->addChildAtPosition(label, Anchor::Center, ccp(-55.f, y));
    }

    void actualizarTexto() {
        int porcentaje = static_cast<int>(velocidad() * 100.f + 0.5f);
        m_texto->setString(fmt::format("Velocidad: {}%", porcentaje).c_str());
    }

    void onVelocidad(CCObject*) {
        float valor = m_slider->getThumb()->getValue();
        Mod::get()->setSavedValue<double>("velocidad", 0.1 + valor * 0.8);
        actualizarTexto();
    }

    void onNoclip(CCObject*) {
        Mod::get()->setSavedValue("noclip", !activo("noclip"));
    }

    void onLento(CCObject*) {
        Mod::get()->setSavedValue("lento", !activo("lento"));
    }

public:
    static ModMenu* create() {
        auto popup = new ModMenu;
        if (popup->init()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

static CCMenuItemSpriteExtra* crearBoton(CCObject* destino, SEL_MenuHandler accion) {
    auto sprite = ButtonSprite::create("Mods");
    sprite->setScale(0.7f);
    auto boton = CCMenuItemSpriteExtra::create(sprite, destino, accion);
    boton->setID("mod-menu"_spr);
    return boton;
}

class $modify(MiMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(crearBoton(this, menu_selector(MiMenuLayer::abrir)));
            menu->updateLayout();
        }
        return true;
    }

    void abrir(CCObject*) {
        ModMenu::create()->show();
    }
};

class $modify(MiPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        // Menu propio en la esquina inferior derecha
        auto tam = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition(ccp(0.f, 0.f));

        auto boton = crearBoton(this, menu_selector(MiPauseLayer::abrir));
        boton->setPosition(ccp(tam.width - 50.f, 50.f));

        menu->addChild(boton);
        this->addChild(menu, 100);
    }

    void abrir(CCObject*) {
        ModMenu::create()->show();
    }
};

class $modify(MiPlayLayer, PlayLayer) {
    struct Fields {
        bool trampa = false; // se usaron trucos en este intento
    };

    void postUpdate(float dt) {
        if (activo("noclip") || activo("lento")) m_fields->trampa = true;
        PlayLayer::postUpdate(dt);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (object != m_anticheatSpike && activo("noclip")) {
            m_fields->trampa = true;
            return;
        }
        // Con trampa, la muerte no guarda record
        bool antes = m_isTestMode;
        if (m_fields->trampa) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = antes;
    }

    void resetLevel() {
        // En practica se conserva la marca al volver a un checkpoint
        if (!m_isPracticeMode) m_fields->trampa = false;
        PlayLayer::resetLevel();
    }

    void levelComplete() {
        if (!m_fields->trampa) {
            PlayLayer::levelComplete();
            return;
        }
        Notification::create("Usaste trucos: nivel reiniciado", NotificationIcon::Warning)->show();
        queueInMainThread([capa = Ref<PlayLayer>(this)] {
            if (capa->getParent()) capa->resetLevelFromStart();
        });
    }
};

class $modify(CCScheduler) {
    void update(float dt) {
        if (PlayLayer::get() && activo("lento")) dt *= velocidad();
        CCScheduler::update(dt);
    }
};
