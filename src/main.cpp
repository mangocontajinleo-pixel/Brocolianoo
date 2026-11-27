#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCParticleBatchNode.hpp>

using namespace geode::prelude;

static bool activo(char const* clave) {
    return Mod::get()->getSavedValue<bool>(clave, false);
}

// Velocidad de la camara lenta: de 0.1 (10%) a 0.9 (90%)
static float velocidad() {
    return static_cast<float>(Mod::get()->getSavedValue<double>("velocidad", 0.5));
}

// Velocidad de la camara rapida: de 1.1 (110%) a 3.0 (300%)
static float velocidadRapida() {
    return static_cast<float>(Mod::get()->getSavedValue<double>("velocidad-rapida", 1.5));
}

// Colores del menu (cambialos aqui)
static ccColor3B const FONDO = {14, 14, 26};

class ModMenu : public Popup {
protected:
    Slider* m_sliderLento = nullptr;
    Slider* m_sliderRapido = nullptr;
    CCLabelBMFont* m_textoLento = nullptr;
    CCLabelBMFont* m_textoRapido = nullptr;
    std::vector<CCMenuItemToggler*> m_casillas;
    CCLayerColor* m_marca = nullptr;
    std::vector<CCNode*> m_pagina;    // lo que se ve en la categoria actual
    std::vector<char const*> m_claves; // opcion de cada casilla

    bool init() {
        if (!Popup::init(280.f, 240.f, "square02b_001.png")) return false;
        m_bgSprite->setColor(FONDO);
        m_bgSprite->setOpacity(235);
        this->setTitle("MOD MENU", "bigFont.fnt", 0.65f);

        // Ocultar la X y poner "Salir" arriba en medio
        m_closeBtn->setVisible(false);
        auto salirSprite = ButtonSprite::create("Salir", "bigFont.fnt", "GJ_button_05.png", 0.8f);
        salirSprite->setScale(0.65f);
        auto salir = CCMenuItemSpriteExtra::create(
            salirSprite, this, menu_selector(ModMenu::onSalir));
        m_buttonMenu->addChildAtPosition(salir, Anchor::Top, ccp(0.f, 6.f));

        // Linea neon bajo las categorias
        auto linea = CCLayerColor::create({0, 230, 255, 170}, 240.f, 1.5f);
        linea->setPosition(ccp(20.f, 171.f));
        m_mainLayer->addChild(linea);
        m_marca = CCLayerColor::create({0, 230, 255, 255}, 50.f, 2.5f);
        m_mainLayer->addChild(m_marca);

        pestana("Trucos", -92.f, 0);
        pestana("Velocidad", 0.f, 1);
        pestana("Visual", 92.f, 2);
        mostrar(0);
        return true;
    }

    void onSalir(CCObject*) {
        m_closeBtn->activate(); // cierra igual que la X
    }

    void pestana(char const* texto, float x, int numero) {
        auto sprite = ButtonSprite::create(texto, "bigFont.fnt", "GJ_button_05.png", 0.8f);
        sprite->setScale(0.65f);
        auto boton = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(ModMenu::onPestana));
        boton->setTag(numero);
        m_buttonMenu->addChildAtPosition(boton, Anchor::Center, ccp(x, 74.f));
    }

    void onPestana(CCObject* sender) {
        mostrar(static_cast<CCNode*>(sender)->getTag());
    }

    // Para agregar hacks: ponlos en una categoria o crea otra
    void mostrar(int numero) {
        for (auto nodo : m_pagina) nodo->removeFromParent();
        m_pagina.clear();
        m_claves.clear();
        m_casillas.clear();

        // Raya neon bajo la categoria abierta
        m_marca->setPosition(ccp(115.f + (numero - 1) * 92.f, 180.f));

        if (numero == 0) {
            agregar("Noclip", 20.f, "noclip");
            agregar("Congelar jugador", -15.f, "congelar");
            agregar("Sin pinchos", -50.f, "sin-pinchos");
        } else if (numero == 1) {
            m_textoLento = agregar("", 28.f, "lento");
            m_sliderLento = barra((velocidad() - 0.1f) / 0.8f, -1.f,
                menu_selector(ModMenu::onLenta));
            m_textoRapido = agregar("", -37.f, "rapido");
            m_sliderRapido = barra((velocidadRapida() - 1.1f) / 1.9f, -68.f,
                menu_selector(ModMenu::onRapida));
            actualizarTextos();
        } else {
            agregar("Ver hitboxes", 20.f, "hitbox");
            agregar("Sin particulas", -15.f, "sin-particulas");
            agregar("Ocultar intentos", -50.f, "ocultar-intentos");
            agregar("Ocultar jugador", -85.f, "ocultar-jugador");
        }
    }

    Slider* barra(float valor, float y, SEL_MenuHandler accion) {
        auto slider = Slider::create(this, accion, 0.8f);
        slider->setValue(valor);
        m_mainLayer->addChildAtPosition(slider, Anchor::Center, ccp(0.f, y));
        m_pagina.push_back(slider);
        return slider;
    }

    CCLabelBMFont* agregar(char const* texto, float y, char const* clave) {
        auto casilla = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(ModMenu::onCasilla), 0.7f);
        casilla->toggle(activo(clave));
        casilla->setTag(static_cast<int>(m_claves.size()));
        m_claves.push_back(clave);
        m_buttonMenu->addChildAtPosition(casilla, Anchor::Center, ccp(-90.f, y));
        m_pagina.push_back(casilla);
        m_casillas.push_back(casilla);

        auto label = CCLabelBMFont::create(texto, "bigFont.fnt");
        label->setScale(0.45f);
        label->setAnchorPoint(ccp(0.f, 0.5f));
        m_mainLayer->addChildAtPosition(label, Anchor::Center, ccp(-65.f, y));
        m_pagina.push_back(label);
        return label;
    }

    void onCasilla(CCObject* sender) {
        std::string clave = m_claves[static_cast<CCNode*>(sender)->getTag()];
        bool nuevo = !activo(clave.c_str());
        Mod::get()->setSavedValue(clave, nuevo);

        // Lenta y rapida no pueden estar activas a la vez
        if (nuevo && (clave == "lento" || clave == "rapido")) {
            Mod::get()->setSavedValue(clave == "lento" ? "rapido" : "lento", false);
            auto otra = m_casillas[clave == "lento" ? 1 : 0];
            otra->toggle(false);
        }
    }

    void actualizarTextos() {
        int lenta = static_cast<int>(velocidad() * 100.f + 0.5f);
        int rapida = static_cast<int>(velocidadRapida() * 100.f + 0.5f);
        m_textoLento->setString(fmt::format("Lenta: {}%", lenta).c_str());
        m_textoRapido->setString(fmt::format("Rapida: {}%", rapida).c_str());
    }

    void onLenta(CCObject*) {
        float valor = m_sliderLento->getThumb()->getValue();
        Mod::get()->setSavedValue<double>("velocidad", 0.1 + valor * 0.8);
        actualizarTextos();
    }

    void onRapida(CCObject*) {
        float valor = m_sliderRapido->getThumb()->getValue();
        Mod::get()->setSavedValue<double>("velocidad-rapida", 1.1 + valor * 1.9);
        actualizarTextos();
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
    auto sprite = ButtonSprite::create("Mods", "bigFont.fnt", "GJ_button_05.png", 0.8f);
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
        bool hitbox = false; // el mod esta dibujando hitboxes
        bool oculto = false; // el mod oculto el texto de intentos
        bool ocultoP1 = false; // el mod oculto al jugador 1
        bool ocultoP2 = false; // el mod oculto al jugador 2
    };

    void postUpdate(float dt) {
        if (activo("noclip") || activo("lento") || activo("hitbox") || activo("congelar") || activo("rapido")
            || activo("ocultar-jugador") || activo("sin-pinchos")) m_fields->trampa = true;
        PlayLayer::postUpdate(dt);
        dibujarHitboxes();
        ocultarIntentos();
        ocultarJugador(m_player1, m_fields->ocultoP1);
        ocultarJugador(m_player2, m_fields->ocultoP2);
    }

    void ocultarJugador(PlayerObject* jugador, bool& oculto) {
        if (!jugador) return;
        if (activo("ocultar-jugador")) {
            if (jugador->isVisible()) {
                jugador->setVisible(false);
                oculto = true;
            }
        } else if (oculto) {
            jugador->setVisible(true);
            oculto = false;
        }
    }

    // No cuenta como trampa
    void ocultarIntentos() {
        if (!m_attemptLabel) return;
        if (activo("ocultar-intentos")) {
            m_attemptLabel->setVisible(false);
            m_fields->oculto = true;
        } else if (m_fields->oculto) {
            m_attemptLabel->setVisible(true);
            m_fields->oculto = false;
        }
    }

    void dibujarHitboxes() {
        if (!m_debugDrawNode) return;
        if (activo("hitbox")) {
            bool antes = m_isDebugDrawEnabled;
            m_isDebugDrawEnabled = true;
            updateDebugDraw();
            m_isDebugDrawEnabled = antes;
            m_debugDrawNode->setVisible(true);
            m_fields->hitbox = true;
        } else if (m_fields->hitbox) {
            m_debugDrawNode->clear();
            m_debugDrawNode->setVisible(false);
            m_fields->hitbox = false;
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (object != m_anticheatSpike && activo("noclip")) {
            m_fields->trampa = true;
            return;
        }
        // Sin pinchos: peligros que no son redondos (las sierras si matan)
        if (object && object != m_anticheatSpike && activo("sin-pinchos") &&
            object->m_objectType == GameObjectType::Hazard &&
            object->m_objectRadius <= 0.f) {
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
        if (PlayLayer::get()) {
            if (activo("lento")) dt *= velocidad();
            else if (activo("rapido")) dt *= velocidadRapida();
        }
        CCScheduler::update(dt);
    }
};

// No dibujar particulas (no cuenta como trampa)
class $modify(CCParticleSystemQuad) {
    void draw() {
        if (!activo("sin-particulas")) CCParticleSystemQuad::draw();
    }
};

class $modify(CCParticleBatchNode) {
    void draw() {
        if (!activo("sin-particulas")) CCParticleBatchNode::draw();
    }
};

// Congelar: el jugador deja de actualizarse dentro del nivel
class $modify(PlayerObject) {
    void update(float dt) {
        auto capa = PlayLayer::get();
        if (capa && activo("congelar") &&
            (this == capa->m_player1 || this == capa->m_player2)) return;
        PlayerObject::update(dt);
    }
};
