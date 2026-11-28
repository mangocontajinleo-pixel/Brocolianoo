#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <cmath>
#include <random>

using namespace geode::prelude;

enum Efecto {
    NADA = -1, LENTO, RAPIDO, REVES, ESPEJO, TERREMOTO, MAREO,
    GIGANTE, MINI, INVISIBLE, ARCOIRIS, APAGON, ZOOM, TOTAL
};

static const char* NOMBRES[TOTAL] = {
    "Camara lenta", "Turbo", "Mundo al reves", "Espejo", "Terremoto", "Mareo",
    "Jugador gigante", "Jugador mini", "Fantasma", "Arcoiris", "Apagon", "Zoom"
};

static std::mt19937 rng{std::random_device{}()};
static int azar(int min, int max) {
    return std::uniform_int_distribution<int>(min, max)(rng);
}

class $modify(CaosLayer, PlayLayer) {
    struct Fields {
        int efecto = NADA;
        int anterior = NADA;
        float reloj = 0.f;
        float colorReloj = 0.f;
        ccColor3B color = {255, 255, 255};
        CCLayerColor* sombra = nullptr;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        // Modo seguro: con caos no se guarda progreso
        m_isTestMode = true;

        auto sombra = CCLayerColor::create(ccc4(0, 0, 0, 0));
        this->addChild(sombra, 1000);
        m_fields->sombra = sombra;

        this->schedule(schedule_selector(CaosLayer::tick));
        return true;
    }

    void tick(float dt) {
        auto f = m_fields.self();
        if (!m_player1 || m_player1->m_isDead) return;

        // Tiempo real, aunque haya camara lenta o turbo
        float escala = CCDirector::get()->getScheduler()->getTimeScale();
        float real = escala > 0.f ? dt / escala : dt;
        f->reloj += real;

        if (f->efecto == NADA) {
            auto espera = Mod::get()->getSettingValue<int64_t>("espera");
            if (f->reloj >= espera) empezar();
            return;
        }

        auto duracion = Mod::get()->getSettingValue<int64_t>("duracion");
        if (f->reloj >= duracion) {
            terminar();
            return;
        }

        float t = f->reloj;
        switch (f->efecto) {
            case LENTO: velocidad(0.7f); break;
            case RAPIDO: velocidad(1.35f); break;
            case REVES: this->setRotation(180.f); break;
            case ESPEJO: this->setScaleX(-1.f); break;
            case TERREMOTO: this->setPosition(ccp(azar(-5, 5), azar(-5, 5))); break;
            case MAREO: this->setRotation(std::sin(t * 4.f) * 12.f); break;
            case GIGANTE: m_player1->setScale(m_player1->m_vehicleSize * 2.f); break;
            case MINI: m_player1->setScale(m_player1->m_vehicleSize * 0.4f); break;
            case INVISIBLE: m_player1->setVisible(false); break;
            case ARCOIRIS:
                f->colorReloj += real;
                if (f->colorReloj > 0.1f) {
                    f->colorReloj = 0.f;
                    m_player1->setColor(ccc3(azar(0, 255), azar(0, 255), azar(0, 255)));
                }
                break;
            case APAGON:
                f->sombra->setOpacity(static_cast<GLubyte>(std::abs(std::sin(t * 3.f)) * 220));
                break;
            case ZOOM: this->setScale(1.3f); break;
            default: break;
        }
    }

    void velocidad(float v) {
        CCDirector::get()->getScheduler()->setTimeScale(v);
    }

    void empezar() {
        auto f = m_fields.self();
        int nuevo = azar(0, TOTAL - 1);
        if (nuevo == f->anterior) nuevo = (nuevo + 1) % TOTAL;

        f->efecto = nuevo;
        f->reloj = 0.f;
        f->color = m_player1->getColor();
        Notification::create(NOMBRES[nuevo], NotificationIcon::Info, 1.f)->show();
    }

    void terminar() {
        auto f = m_fields.self();
        if (f->efecto != NADA && m_player1) {
            if (f->efecto == GIGANTE || f->efecto == MINI)
                m_player1->setScale(m_player1->m_vehicleSize);
            if (f->efecto == INVISIBLE) m_player1->setVisible(true);
            if (f->efecto == ARCOIRIS) m_player1->setColor(f->color);
            f->anterior = f->efecto;
        }
        f->efecto = NADA;
        f->reloj = 0.f;

        velocidad(1.f);
        this->setRotation(0.f);
        this->setScale(1.f);
        this->setPosition(ccp(0, 0));
        if (f->sombra) f->sombra->setOpacity(0);
    }

    void resetLevel() {
        terminar();
        PlayLayer::resetLevel();
        m_isTestMode = true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        if (m_player1 && m_player1->m_isDead) velocidad(1.f);
    }

    void pauseGame(bool unfocused) {
        velocidad(1.f);
        PlayLayer::pauseGame(unfocused);
    }

    void levelComplete() {
        terminar();
        m_isTestMode = true;
        PlayLayer::levelComplete();
    }

    void onQuit() {
        terminar();
        PlayLayer::onQuit();
    }
};
