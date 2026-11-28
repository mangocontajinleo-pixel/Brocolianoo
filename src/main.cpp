#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCParticleBatchNode.hpp>

#include <imgui-cocos.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <cstdio>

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

// ---------- Idioma ----------
static bool enIngles() {
    return activo("ingles");
}

// Devuelve el texto segun el idioma elegido
static char const* tr(char const* es, char const* en) {
    return enIngles() ? en : es;
}

// ---------- Colores del menu ----------
struct Tema {
    char const* es;
    char const* en;
    float r, g, b;
};

static constexpr Tema TEMAS[] = {
    {"Morado", "Purple", 0.45f, 0.41f, 0.94f},
    {"Azul", "Blue", 0.20f, 0.55f, 0.95f},
    {"Rojo", "Red", 0.90f, 0.25f, 0.30f},
    {"Verde", "Green", 0.20f, 0.75f, 0.40f},
    {"Naranja", "Orange", 0.95f, 0.55f, 0.15f},
    {"Rosa", "Pink", 0.93f, 0.35f, 0.70f},
};
static constexpr int TOTAL_TEMAS = 6;

static int temaActual() {
    int i = static_cast<int>(Mod::get()->getSavedValue<int64_t>("color", 0));
    return (i < 0 || i >= TOTAL_TEMAS) ? 0 : i;
}

// Color principal; "brillo" menor que 1 lo oscurece
static ImVec4 acento(float brillo = 1.f) {
    auto const& t = TEMAS[temaActual()];
    return ImVec4(t.r * brillo, t.g * brillo, t.b * brillo, 1.f);
}

// ---------- Menu hecho con ImGui ----------
static bool abierto = false; // si el menu debe estar abierto (objetivo de la animacion)
static int seccion = 0;      // categoria abierta
static int clics = 0;        // clics del intento actual

// ---------- Animacion de abrir / cerrar ----------
static float animacion = 0.f;                 // progreso lineal: 0 = cerrado, 1 = abierto
static constexpr float DURACION_ABRIR = 0.22f;  // segundos
static constexpr float DURACION_CERRAR = 0.16f; // segundos

// Suavizado: empieza rapido y frena al final
static float suavizar(float t) {
    float u = 1.f - t;
    return 1.f - u * u * u;
}

// Color con la transparencia de la animacion aplicada (para dibujos propios)
static ImU32 colorAnim(int r, int g, int b, int a) {
    float alfa = ImGui::GetStyle().Alpha;
    return IM_COL32(r, g, b, static_cast<int>(a * alfa));
}

static void casilla(char const* texto, char const* clave) {
    bool valor = activo(clave);
    if (ImGui::Checkbox(texto, &valor)) {
        Mod::get()->setSavedValue<bool>(clave, valor);
    }
}

// Posicion del dedo, guardada directamente desde los toques
static ImVec2 dedo;
static bool dedoAbajo = false;
static bool dedoNuevo = false;
static ImGuiID arrastrando = 0;

// Desplazamiento propio (reemplaza la barra de ImGui)
static float desplazamiento = 0.f;
static float desplazamientoMaximo = 0.f;
static bool arrastrandoScroll = false;
static float agarre = 0.f; // distancia entre el dedo y el borde de la manija

static void barraDesplazamiento(float ancho, float e) {
    float alto = ImGui::GetContentRegionAvail().y;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(ancho, alto));

    // Si todo cabe en pantalla, no se dibuja
    if (desplazamientoMaximo <= 0.f) {
        desplazamiento = 0.f;
        arrastrandoScroll = false;
        return;
    }

    float manija = alto * alto / (alto + desplazamientoMaximo);
    if (manija < 36.f * e) manija = 36.f * e;
    if (manija > alto * 0.85f) manija = alto * 0.85f;
    float recorrido = alto - manija;
    float y = p.y + recorrido * desplazamiento / desplazamientoMaximo;

    // El area tactil es un poco mas ancha que la barra
    float extra = 6.f * e;
    if (dedoNuevo && dedo.x >= p.x - extra && dedo.x <= p.x + ancho + extra &&
        dedo.y >= p.y && dedo.y <= p.y + alto) {
        arrastrandoScroll = true;
        // En la manija: se agarra donde tocaste. Fuera: salta ahi
        agarre = (dedo.y >= y && dedo.y <= y + manija) ? dedo.y - y : manija * 0.5f;
    }
    if (arrastrandoScroll) {
        float t = (dedo.y - agarre - p.y) / recorrido;
        t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
        desplazamiento = t * desplazamientoMaximo;
        y = p.y + recorrido * t;
        if (!dedoAbajo) arrastrandoScroll = false;
    }

    auto lienzo = ImGui::GetWindowDrawList();
    float redondo = ancho * 0.5f;
    ImVec4 c = acento(arrastrandoScroll ? 1.f : 0.8f);
    lienzo->AddRectFilled(p, ImVec2(p.x + ancho, p.y + alto),
        colorAnim(45, 45, 65, 255), redondo);
    lienzo->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + ancho, y + manija),
        colorAnim(static_cast<int>(c.x * 255), static_cast<int>(c.y * 255),
            static_cast<int>(c.z * 255), 255), redondo);
}

// Barra propia: toca o desliza, y usa - / + para ajustar de 5 en 5
static bool barraVelocidad(int& valor, int minimo, int maximo, float e) {
    int antes = valor;
    float alto = 30.f * e;

    if (ImGui::Button("-", ImVec2(alto, alto))) valor -= 5;
    ImGui::SameLine();

    float ancho = ImGui::GetContentRegionAvail().x - alto - ImGui::GetStyle().ItemSpacing.x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGuiID id = ImGui::GetID("barra");
    ImGui::Dummy(ImVec2(ancho, alto));

    float margen = 10.f * e;
    float largo = ancho - margen * 2.f;

    float arriba = ImGui::GetWindowPos().y;
    float abajo = arriba + ImGui::GetWindowSize().y;
    if (dedoNuevo && dedo.y >= arriba && dedo.y <= abajo &&
        dedo.x >= p.x && dedo.x <= p.x + ancho &&
        dedo.y >= p.y && dedo.y <= p.y + alto) {
        arrastrando = id;
    }
    if (arrastrando == id) {
        float t = (dedo.x - p.x - margen) / largo;
        t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
        valor = minimo + static_cast<int>(t * (maximo - minimo) / 5.f + 0.5f) * 5;
        if (!dedoAbajo) arrastrando = 0;
    }

    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(alto, alto))) valor += 5;

    if (valor < minimo) valor = minimo;
    if (valor > maximo) valor = maximo;

    // Dibujo de la barra
    auto lienzo = ImGui::GetWindowDrawList();
    float y = p.y + alto * 0.5f;
    float x0 = p.x + margen;
    float x = x0 + largo * (valor - minimo) / static_cast<float>(maximo - minimo);
    float grosor = 4.f * e;
    ImVec4 c = acento();
    lienzo->AddRectFilled(ImVec2(x0, y - grosor), ImVec2(x0 + largo, y + grosor),
        colorAnim(45, 45, 65, 255), grosor);
    lienzo->AddRectFilled(ImVec2(x0, y - grosor), ImVec2(x, y + grosor),
        colorAnim(static_cast<int>(c.x * 255), static_cast<int>(c.y * 255),
            static_cast<int>(c.z * 255), 255), grosor);
    lienzo->AddCircleFilled(ImVec2(x, y), 9.f * e, colorAnim(255, 255, 255, 255));

    return valor != antes;
}

static void velocidadControl(char const* texto, char const* clave, char const* otra,
                             char const* guardado, float actual, int minimo, int maximo, float e) {
    bool valor = activo(clave);
    if (ImGui::Checkbox(texto, &valor)) {
        Mod::get()->setSavedValue<bool>(clave, valor);
        // Lenta y rapida no pueden estar activas a la vez
        if (valor) Mod::get()->setSavedValue<bool>(otra, false);
    }
    int porcentaje = static_cast<int>(actual * 100.f + 0.5f);
    ImGui::PushID(clave);
    ImGui::Text(tr("Velocidad: %d%%", "Speed: %d%%"), porcentaje);
    if (barraVelocidad(porcentaje, minimo, maximo, e)) {
        Mod::get()->setSavedValue<double>(guardado, porcentaje / 100.0);
    }
    ImGui::PopID();
}

// ---------- Pestana de configuracion ----------
static void dibujarConfig(float e) {
    float espacio = ImGui::GetStyle().ItemSpacing.x;
    float mitad = (ImGui::GetContentRegionAvail().x - espacio) / 2.f;
    float tercio = (ImGui::GetContentRegionAvail().x - espacio * 2.f) / 3.f;

    ImGui::Text("%s", tr("Idioma", "Language"));
    bool ingles = enIngles();
    for (int i = 0; i < 2; i++) {
        bool elegido = ingles == (i == 1);
        if (i > 0) ImGui::SameLine();
        if (elegido) ImGui::PushStyleColor(ImGuiCol_Button, acento(0.6f));
        if (ImGui::Button(i == 0 ? "Español" : "English", ImVec2(mitad, 30.f * e))) {
            Mod::get()->setSavedValue<bool>("ingles", i == 1);
        }
        if (elegido) ImGui::PopStyleColor();
    }

    ImGui::Text("%s", tr("Color del menu", "Menu color"));
    int actual = temaActual();
    for (int i = 0; i < TOTAL_TEMAS; i++) {
        auto const& t = TEMAS[i];
        if (i % 3 != 0) ImGui::SameLine();
        ImGui::PushID(i);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(t.r * 0.65f, t.g * 0.65f, t.b * 0.65f, 1.f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(t.r * 0.8f, t.g * 0.8f, t.b * 0.8f, 1.f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(t.r, t.g, t.b, 1.f));
        if (ImGui::Button(tr(t.es, t.en), ImVec2(tercio, 30.f * e))) {
            Mod::get()->setSavedValue<int64_t>("color", i);
        }
        ImGui::PopStyleColor(3);
        // Borde blanco en el color elegido
        if (i == actual) {
            ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                colorAnim(255, 255, 255, 255), 5.f * e, 0, 2.f * e);
        }
        ImGui::PopID();
    }

    bool animar = Mod::get()->getSavedValue<bool>("animaciones", true);
    if (ImGui::Checkbox(tr("Animaciones", "Animations"), &animar)) {
        Mod::get()->setSavedValue<bool>("animaciones", animar);
    }

    // Solo restablece la configuracion, no apaga tus hacks
    if (ImGui::Button(tr("Restablecer", "Reset"), ImVec2(-1.f, 30.f * e))) {
        Mod::get()->setSavedValue<bool>("ingles", false);
        Mod::get()->setSavedValue<int64_t>("color", 0);
        Mod::get()->setSavedValue<bool>("animaciones", true);
    }
}

// ---------- Contador de FPS con la fuente de Geometry Dash ----------
static CCLabelBMFont* etiquetaFps = nullptr; // vive en todas las escenas
static float fpsTiempo = 0.f;
static int fpsFrames = 0;

static void actualizarContador(float dt) {
    if (!activo("mostrar-fps")) {
        if (etiquetaFps) etiquetaFps->setVisible(false);
        fpsTiempo = 0.f;
        fpsFrames = 0;
        return;
    }
    if (!etiquetaFps) {
        auto tam = CCDirector::get()->getWinSize();
        etiquetaFps = CCLabelBMFont::create("FPS: 0", "bigFont.fnt");
        etiquetaFps->setAnchorPoint(ccp(0.f, 1.f));
        etiquetaFps->setScale(0.4f);
        etiquetaFps->setOpacity(210);
        etiquetaFps->setPosition(ccp(6.f, tam.height - 4.f));
        etiquetaFps->setZOrder(10000);
        etiquetaFps->retain(); // se conserva aunque cambie la escena
    }
    etiquetaFps->setVisible(true);

    // Mover la etiqueta a la escena actual cuando cambia (menu, nivel, etc.)
    auto escena = CCDirector::get()->getRunningScene();
    if (escena && etiquetaFps->getParent() != escena) {
        etiquetaFps->removeFromParentAndCleanup(false);
        escena->addChild(etiquetaFps, 10000);
    }

    // Se actualiza 4 veces por segundo para que el numero no parpadee
    fpsTiempo += dt;
    fpsFrames++;
    if (fpsTiempo >= 0.25f) {
        char texto[32];
        std::snprintf(texto, sizeof(texto), "FPS: %d",
            static_cast<int>(fpsFrames / fpsTiempo + 0.5f));
        etiquetaFps->setString(texto);
        fpsTiempo = 0.f;
        fpsFrames = 0;
    }
}

static void dibujarMenu() {
    // Avanzar la animacion hacia abierto / cerrado
    float dt = ImGui::GetIO().DeltaTime;
    if (dt > 0.1f) dt = 0.1f; // evita saltos si hay un tiron
    if (!Mod::get()->getSavedValue<bool>("animaciones", true)) {
        animacion = abierto ? 1.f : 0.f; // sin animacion: cambio instantaneo
    } else if (abierto) {
        animacion += dt / DURACION_ABRIR;
        if (animacion > 1.f) animacion = 1.f;
    } else {
        animacion -= dt / DURACION_CERRAR;
        if (animacion < 0.f) animacion = 0.f;
    }

    // Totalmente cerrado: no dibujar nada
    if (!abierto && animacion <= 0.f) {
        arrastrando = 0;
        arrastrandoScroll = false;
        dedoAbajo = false;
        return;
    }

    float suave = suavizar(animacion);

    // Tamanos segun la pantalla del celular
    ImVec2 pantalla = ImGui::GetIO().DisplaySize;
    float e = pantalla.y / 330.f;
    auto& estilo = ImGui::GetStyle();
    estilo.FontSizeBase = 14.f * e;
    estilo.FontScaleMain = 1.f;
    estilo.WindowRounding = 8.f * e;
    estilo.FrameRounding = 5.f * e;
    estilo.ChildRounding = 5.f * e;
    estilo.WindowPadding = ImVec2(8.f * e, 8.f * e);
    estilo.FramePadding = ImVec2(6.f * e, 5.f * e);
    estilo.ItemSpacing = ImVec2(6.f * e, 7.f * e);
    estilo.ItemInnerSpacing = ImVec2(6.f * e, 4.f * e);
    estilo.GrabMinSize = 18.f * e;

    // Colores oscuros con el acento elegido
    estilo.Colors[ImGuiCol_Text] = ImVec4(1.f, 1.f, 1.f, 1.f);
    estilo.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.09f, 0.95f);
    estilo.Colors[ImGuiCol_ChildBg] = ImVec4(0.09f, 0.09f, 0.13f, 1.f);
    estilo.Colors[ImGuiCol_Button] = ImVec4(0.14f, 0.14f, 0.19f, 1.f);
    estilo.Colors[ImGuiCol_ButtonHovered] = acento(0.35f);
    estilo.Colors[ImGuiCol_ButtonActive] = acento(0.7f);
    estilo.Colors[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.16f, 0.23f, 1.f);
    estilo.Colors[ImGuiCol_FrameBgHovered] = acento(0.35f);
    estilo.Colors[ImGuiCol_FrameBgActive] = acento(0.5f);
    estilo.Colors[ImGuiCol_CheckMark] = acento();
    estilo.Colors[ImGuiCol_SliderGrab] = acento();
    estilo.Colors[ImGuiCol_SliderGrabActive] = acento();

    // Animacion: aparece con fundido y crece desde el 85% hasta el 100%
    float escala = 0.85f + 0.15f * suave;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, suave);

    ImVec2 tam(pantalla.x * 0.7f * escala, pantalla.y * 0.8f * escala);
    ImGui::SetNextWindowSize(tam, ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(pantalla.x * 0.5f, pantalla.y * 0.5f),
        ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::Begin("##modmenu", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings);

    // Boton Salir arriba en medio
    float ancho = ImGui::GetWindowSize().x;
    ImGui::SetCursorPosX(ancho * 0.4f);
    if (ImGui::Button(tr("Salir", "Close"), ImVec2(ancho * 0.2f, 0.f))) {
        abierto = false; // la animacion de cierre se encarga del resto
        arrastrando = 0;
    }

    // Barra lateral
    ImGui::BeginChild("lateral", ImVec2(ancho * 0.28f, 0.f), ImGuiChildFlags_AlwaysUseWindowPadding);
    char const* nombres[] = {
        tr("Trucos", "Cheats"), tr("Velocidad", "Speed"), "Visual",
        tr("Utilidad", "Utility"), tr("Config", "Settings")
    };
    for (int i = 0; i < 5; i++) {
        bool elegida = seccion == i;
        if (elegida) ImGui::PushStyleColor(ImGuiCol_Button, acento(0.6f));
        ImGui::PushID(i); // el boton no cambia de identidad al cambiar idioma
        if (ImGui::Button(nombres[i], ImVec2(-1.f, 31.f * e))) {
            seccion = i;
            desplazamiento = 0.f; // cada pestana empieza arriba
            arrastrandoScroll = false;
        }
        ImGui::PopID();
        if (elegida) ImGui::PopStyleColor();
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Contenido de la categoria
    float anchoBarra = 14.f * e;
    ImGui::BeginChild("contenido",
        ImVec2(-(anchoBarra + estilo.ItemSpacing.x), 0.f),
        ImGuiChildFlags_AlwaysUseWindowPadding,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::SetScrollY(desplazamiento);
    if (seccion == 0) {
        casilla("Noclip", "noclip");
        casilla(tr("Congelar jugador", "Freeze player"), "congelar");
        casilla(tr("Sin pinchos", "No spikes"), "sin-pinchos");
    } else if (seccion == 1) {
        velocidadControl(tr("Camara lenta", "Slow motion"), "lento", "rapido",
            "velocidad", velocidad(), 10, 90, e);
        velocidadControl(tr("Camara rapida", "Fast motion"), "rapido", "lento",
            "velocidad-rapida", velocidadRapida(), 110, 300, e);
    } else if (seccion == 2) {
        casilla(tr("Ver hitboxes", "Show hitboxes"), "hitbox");
        casilla(tr("Sin particulas", "No particles"), "sin-particulas");
        casilla(tr("Ocultar intentos", "Hide attempts"), "ocultar-intentos");
        casilla(tr("Ocultar jugador", "Hide player"), "ocultar-jugador");
        casilla(tr("Sin efecto de muerte", "No death effect"), "sin-muerte");
        casilla(tr("Sin temblor", "No screen shake"), "sin-temblor");
        casilla(tr("Espejo instantaneo", "Instant mirror"), "espejo");
        casilla(tr("Ocultar progreso", "Hide progress"), "ocultar-progreso");
    } else if (seccion == 3) {
        casilla(tr("Desbloquear iconos", "Unlock icons"), "iconos");
        casilla(tr("Copiar niveles", "Copy levels"), "copiar");
        casilla(tr("Mostrar FPS", "Show FPS"), "mostrar-fps");
        casilla(tr("Contador de clics", "Click counter"), "clics");
    } else {
        dibujarConfig(e);
    }
    desplazamientoMaximo = ImGui::GetScrollMaxY();
    if (desplazamiento > desplazamientoMaximo) desplazamiento = desplazamientoMaximo;
    ImGui::EndChild();

    ImGui::SameLine();
    barraDesplazamiento(anchoBarra, e);

    ImGui::End();
    ImGui::PopStyleVar();
    dedoNuevo = false;
}

$on_mod(Loaded) {
    ImGuiCocos::get().setup([] {
        // Fuente lisa de Android (en vez de la pixelada)
        char const* ruta = "/system/fonts/Roboto-Regular.ttf";
        if (FILE* archivo = std::fopen(ruta, "rb")) {
            std::fclose(archivo);
            auto& io = ImGui::GetIO();
            io.FontDefault = io.Fonts->AddFontFromFileTTF(ruta, 36.f);
        }
    }).draw([] {
        dibujarMenu();
    });
}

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
        abierto = true;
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
        abierto = true;
    }
};

class $modify(MiPlayLayer, PlayLayer) {
    struct Fields {
        bool trampa = false; // se usaron trucos en este intento
        bool hitbox = false; // el mod esta dibujando hitboxes
        bool oculto = false; // el mod oculto el texto de intentos
        bool ocultoP1 = false; // el mod oculto al jugador 1
        bool ocultoP2 = false; // el mod oculto al jugador 2
        bool ocultoBarra = false;      // el mod oculto la barra de progreso
        bool ocultoPorcentaje = false; // el mod oculto el porcentaje
        CCLabelBMFont* contador = nullptr; // texto de clics
    };

    void postUpdate(float dt) {
        if (activo("noclip") || activo("lento") || activo("hitbox") || activo("congelar") || activo("rapido")
            || activo("ocultar-jugador") || activo("sin-pinchos") || activo("espejo")) m_fields->trampa = true;
        PlayLayer::postUpdate(dt);
        dibujarHitboxes();
        ocultarIntentos();
        ocultarNodo(m_progressBar, m_fields->ocultoBarra);
        ocultarNodo(m_percentageLabel, m_fields->ocultoPorcentaje);
        mostrarClics();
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

    // No cuenta como trampa. Solo restaura lo que el mod oculto
    void ocultarNodo(CCNode* nodo, bool& oculto) {
        if (!nodo) return;
        if (activo("ocultar-progreso")) {
            if (nodo->isVisible()) {
                nodo->setVisible(false);
                oculto = true;
            }
        } else if (oculto) {
            nodo->setVisible(true);
            oculto = false;
        }
    }

    // No cuenta como trampa
    void mostrarClics() {
        if (!activo("clics")) {
            if (m_fields->contador) m_fields->contador->setVisible(false);
            return;
        }
        if (!m_fields->contador) {
            auto tam = CCDirector::get()->getWinSize();
            auto texto = CCLabelBMFont::create("", "bigFont.fnt");
            texto->setAnchorPoint(ccp(0.f, 1.f));
            texto->setScale(0.4f);
            texto->setOpacity(210);
            texto->setPosition(ccp(6.f, tam.height - 20.f)); // debajo de los FPS
            this->addChild(texto, 1000);
            m_fields->contador = texto;
        }
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%s: %d", tr("Clics", "Clicks"), clics);
        m_fields->contador->setString(buffer);
        m_fields->contador->setVisible(true);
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
        clics = 0;
        PlayLayer::resetLevel();
    }

    void levelComplete() {
        if (!m_fields->trampa) {
            PlayLayer::levelComplete();
            return;
        }
        Notification::create(tr("Usaste trucos: nivel reiniciado", "Cheats used: level restarted"),
            NotificationIcon::Warning)->show();
        queueInMainThread([capa = Ref<PlayLayer>(this)] {
            if (capa->getParent()) capa->resetLevelFromStart();
        });
    }
};

class $modify(CCScheduler) {
    void update(float dt) {
        actualizarContador(dt); // con el tiempo real, antes de la camara lenta/rapida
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

// Camara y clics (solo el espejo instantaneo cuenta como trampa)
class $modify(GJBaseGameLayer) {
    void shakeCamera(float duracion, float fuerza, float intervalo) {
        if (PlayLayer::get() && activo("sin-temblor")) return;
        GJBaseGameLayer::shakeCamera(duracion, fuerza, intervalo);
    }

    void toggleFlipped(bool volteado, bool sinEfecto) {
        if (PlayLayer::get() && activo("espejo")) sinEfecto = true;
        GJBaseGameLayer::toggleFlipped(volteado, sinEfecto);
    }

    void handleButton(bool presionado, int boton, bool jugador1) {
        // Boton 1 = salto
        if (presionado && boton == 1 && PlayLayer::get()) clics++;
        GJBaseGameLayer::handleButton(presionado, boton, jugador1);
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

    // No cuenta como trampa
    void playDeathEffect() {
        if (PlayLayer::get() && activo("sin-muerte")) return;
        PlayerObject::playDeathEffect();
    }
};

// Con el menu abierto, los toques van directo a ImGui y no al juego
class $modify(CCTouchDispatcher) {
    static void onModify(auto& self) {
        (void)self.setHookPriorityPre("cocos2d::CCTouchDispatcher::touches", Priority::First);
    }

    void touches(CCSet* toques, CCEvent* evento, unsigned int tipo) {
        auto toque = toques ? static_cast<CCTouch*>(toques->anyObject()) : nullptr;
        if (!abierto || !toque) {
            CCTouchDispatcher::touches(toques, evento, tipo);
            return;
        }
        auto& io = ImGui::GetIO();
        auto juego = CCDirector::get()->getWinSize();
        auto punto = toque->getLocation();
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        dedo = ImVec2(
            punto.x / juego.width * io.DisplaySize.x,
            (1.f - punto.y / juego.height) * io.DisplaySize.y);
        dedoAbajo = tipo < 2;
        if (tipo == 0) dedoNuevo = true;
        io.AddMousePosEvent(dedo.x, dedo.y);
        // 0 = empieza el toque, 1 = se mueve, 2 y 3 = termina
        if (tipo == 0) io.AddMouseButtonEvent(0, true);
        else if (tipo >= 2) io.AddMouseButtonEvent(0, false);
    }
};

// Iconos y colores desbloqueados (no cambia tu partida guardada de logros)
class $modify(GameManager) {
    bool isIconUnlocked(int id, IconType tipo) {
        if (activo("iconos")) return true;
        return GameManager::isIconUnlocked(id, tipo);
    }

    bool isColorUnlocked(int id, UnlockType tipo) {
        if (activo("iconos")) return true;
        return GameManager::isColorUnlocked(id, tipo);
    }
};

// Copiar niveles: contrasena 1 significa "copia libre"
class $modify(LevelInfoLayer) {
    bool init(GJGameLevel* nivel, bool reto) {
        if (nivel && activo("copiar")) nivel->m_password = 1;
        return LevelInfoLayer::init(nivel, reto);
    }
};
