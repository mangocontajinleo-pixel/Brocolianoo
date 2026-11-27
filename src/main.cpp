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

// Colores del menu estilo Prism (cambialos aqui)
static ccColor3B const FONDO = {15, 15, 20};
static ccColor3B const PANEL = {22, 22, 30};
static ccColor3B const TARJETA = {33, 33, 45};
static ccColor3B const MORADO = {72, 62, 160};

// Rectangulo redondeado de color
static CCNode* caja(float ancho, float alto, ccColor3B color, NineSlice** salida = nullptr) {
    auto nodo = CCNode::create();
    nodo->setContentSize({ancho, alto});
    nodo->setAnchorPoint({0.5f, 0.5f});
    auto fondo = NineSlice::create("square02b_001.png");
    fondo->setContentSize({ancho / 0.2f, alto / 0.2f});
    fondo->setScale(0.2f);
    fondo->setColor(color);
    fondo->setPosition({ancho / 2.f, alto / 2.f});
    nodo->addChild(fondo);
    if (salida) *salida = fondo;
    return nodo;
}

static CCLabelBMFont* letra(CCNode* padre, char const* texto, float escala, CCPoint pos) {
    auto label = CCLabelBMFont::create(texto, "chatFont.fnt");
    label->setScale(escala);
    label->setPosition(pos);
    padre->addChild(label, 2);
    return label;
}

// Interruptor tipo celular
static void pintarSwitch(CCDrawNode* dibujo, bool encendido) {
    dibujo->clear();
    ccColor4F pista = encendido
        ? ccColor4F{0.45f, 0.42f, 0.95f, 1.f}
        : ccColor4F{0.22f, 0.22f, 0.28f, 1.f};
    dibujo->drawSegment(ccp(0.f, 0.f), ccp(15.f, 0.f), 8.f, pista);
    dibujo->drawDot(ccp(encendido ? 15.f : 0.f, 0.f), 6.f, ccColor4F{1.f, 1.f, 1.f, 1.f});
}

class ModMenu : public Popup {
protected:
    Slider* m_sliderLento = nullptr;
    Slider* m_sliderRapido = nullptr;
    CCLabelBMFont* m_textoLento = nullptr;
    CCLabelBMFont* m_textoRapido = nullptr;
    std::vector<NineSlice*> m_fondos;      // fondos de las categorias
    std::vector<CCNode*> m_pagina;         // lo que se ve ahora
    std::vector<char const*> m_claves;     // opcion de cada fila
    std::vector<CCDrawNode*> m_switches;   // interruptor de cada fila

    bool init() {
        if (!Popup::init(380.f, 250.f, "square02b_001.png")) return false;
        m_bgSprite->setColor(FONDO);
        m_bgSprite->setOpacity(245);
        m_closeBtn->setVisible(false);

        m_mainLayer->addChildAtPosition(
            caja(102.f, 200.f, PANEL), Anchor::Center, ccp(-132.f, -17.f));
        m_mainLayer->addChildAtPosition(
            caja(252.f, 200.f, PANEL), Anchor::Center, ccp(55.f, -17.f));

        auto titulo = CCLabelBMFont::create("Mod Menu", "chatFont.fnt");
        titulo->setScale(0.85f);
        m_mainLayer->addChildAtPosition(titulo, Anchor::Center, ccp(-132.f, 104.f));

        // Salir arriba en medio
        auto salirNodo = caja(80.f, 22.f, TARJETA);
        letra(salirNodo, "Salir", 0.7f, ccp(40.f, 12.f));
        auto salir = CCMenuItemSpriteExtra::create(
            salirNodo, this, menu_selector(ModMenu::onSalir));
        m_buttonMenu->addChildAtPosition(salir, Anchor::Center, ccp(0.f, 104.f));

        // Barra lateral
        pestana("Trucos", 62.f, 0);
        pestana("Velocidad", 26.f, 1);
        pestana("Visual", -10.f, 2);

        mostrar(0);
        return true;
    }

    void onSalir(CCObject*) {
        m_closeBtn->activate(); // cierra el menu
    }

    void pestana(char const* texto, float y, int numero) {
        NineSlice* fondo = nullptr;
        auto nodo = caja(92.f, 30.f, PANEL, &fondo);
        letra(nodo, texto, 0.75f, ccp(46.f, 16.f));
        m_fondos.push_back(fondo);

        auto boton = CCMenuItemSpriteExtra::create(
            nodo, this, menu_selector(ModMenu::onPestana));
        boton->setTag(numero);
        boton->m_scaleMultiplier = 1.08f;
        m_buttonMenu->addChildAtPosition(boton, Anchor::Center, ccp(-132.f, y));
    }

    void onPestana(CCObject* sender) {
        mostrar(static_cast<CCNode*>(sender)->getTag());
    }

    // Para agregar hacks: ponlos en una categoria o crea otra
    void mostrar(int numero) {
        for (auto nodo : m_pagina) nodo->removeFromParent();
        m_pagina.clear();
        m_claves.clear();
        m_switches.clear();

        // Resalta la categoria abierta
        for (int i = 0; i < static_cast<int>(m_fondos.size()); i++) {
            m_fondos[i]->setColor(i == numero ? MORADO : PANEL);
        }

        if (numero == 0) {
            fila("Noclip", 62.f, "noclip");
            fila("Congelar jugador", 26.f, "congelar");
            fila("Sin pinchos", -10.f, "sin-pinchos");
        } else if (numero == 1) {
            m_textoLento = fila("", 62.f, "lento");
            m_sliderLento = barra((velocidad() - 0.1f) / 0.8f, 32.f,
                menu_selector(ModMenu::onLenta));
            m_textoRapido = fila("", -8.f, "rapido");
            m_sliderRapido = barra((velocidadRapida() - 1.1f) / 1.9f, -38.f,
                menu_selector(ModMenu::onRapida));
            actualizarTextos();
        } else {
            fila("Ver hitboxes", 62.f, "hitbox");
            fila("Sin particulas", 26.f, "sin-particulas");
            fila("Ocultar intentos", -10.f, "ocultar-intentos");
            fila("Ocultar jugador", -46.f, "ocultar-jugador");
        }
    }

    // Tarjeta completa que se toca para activar el hack
    CCLabelBMFont* fila(char const* texto, float y, char const* clave) {
        auto nodo = caja(236.f, 30.f, TARJETA);
        auto label = letra(nodo, texto, 0.75f, ccp(12.f, 16.f));
        label->setAnchorPoint(ccp(0.f, 0.5f));

        auto dibujo = CCDrawNode::create();
        dibujo->setPosition(ccp(206.f, 15.f));
        pintarSwitch(dibujo, activo(clave));
        nodo->addChild(dibujo, 2);

        auto boton = CCMenuItemSpriteExtra::create(
            nodo, this, menu_selector(ModMenu::onFila));
        boton->setTag(static_cast<int>(m_claves.size()));
        boton->m_scaleMultiplier = 1.03f;
        m_claves.push_back(clave);
        m_switches.push_back(dibujo);
        m_buttonMenu->addChildAtPosition(boton, Anchor::Center, ccp(55.f, y));
        m_pagina.push_back(boton);

        // Animacion de entrada
        nodo->setScale(0.85f);
        nodo->runAction(CCEaseBackOut::create(CCScaleTo::create(0.25f, 1.f)));
        return label;
    }

    Slider* barra(float valor, float y, SEL_MenuHandler accion) {
        auto slider = Slider::create(this, accion, 0.8f);
        slider->setValue(valor);
        m_mainLayer->addChildAtPosition(slider, Anchor::Center, ccp(55.f, y));
        m_pagina.push_back(slider);
        return slider;
    }

    void onFila(CCObject* sender) {
        std::string clave = m_claves[static_cast<CCNode*>(sender)->getTag()];
        bool nuevo = !activo(clave.c_str());
        Mod::get()->setSavedValue(clave, nuevo);

        // Lenta y rapida no pueden estar activas a la vez
        if (nuevo && (clave == "lento" || clave == "rapido")) {
            Mod::get()->setSavedValue(clave == "lento" ? "rapido" : "lento", false);
        }
        for (size_t i = 0; i < m_switches.size(); i++) {
            pintarSwitch(m_switches[i], activo(m_claves[i]));
        }
    }

    void actualizarTextos() {
        int lenta = static_cast<int>(velocidad() * 100.f + 0.5f);
        int rapida = static_cast<int>(velocidadRapida() * 100.f + 0.5f);
        m_textoLento->setString(fmt::format("Camara lenta: {}%", lenta).c_str());
        m_textoRapido->setString(fmt::format("Camara rapida: {}%", rapida).c_str());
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
    auto nodo = caja(46.f, 28.f, MORADO);
    letra(nodo, "Mods", 0.7f, ccp(23.f, 15.f));
    auto boton = CCMenuItemSpriteExtra::create(nodo, destino, accion);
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
