#include "GestorAudio.h"

#include <QDebug>
#include <QString>
#include <QTimer>
#include <QUrl>

namespace {
constexpr double VOLUMEN_MUSICA = 0.35;     // la música queda por debajo de los efectos
constexpr double VOLUMEN_EFECTOS = 0.80;
// Si un efecto se pide mientras su archivo todavía carga, solo suena si el pedido es reciente.
constexpr qint64 VIGENCIA_PEDIDO_MS = 800;
}

GestorAudio::GestorAudio(bool activo, QObject *parent)
    : QObject(parent), activo(activo), musicaActual(Musica::Menu)
{
    reloj.start();
    for (int i = 0; i < TOTAL_SONIDOS; ++i) {
        sonidos[i] = nullptr;
        pendiente[i] = false;
        pedidoEn[i] = 0;
    }

    // Los archivos están dentro del ejecutable (recursos.qrc, carpeta assets/audio).
    cargar(MUSICA_NIVEL,       "musica_nivel.wav",    VOLUMEN_MUSICA,  true);
    cargar(MUSICA_RAPIDIN,     "musica_rapidin.wav",  VOLUMEN_MUSICA,  true);
    cargar(MUSICA_MENU,        "musica_menu.wav",     VOLUMEN_MUSICA,  true);
    cargar(MUSICA_NIVEL2,      "musica_nivel2.wav",   VOLUMEN_MUSICA,  true);
    cargar(FX_CARRIL,          "carril.wav",          VOLUMEN_EFECTOS * 0.6, false);
    cargar(FX_CUENTA,          "cuenta.wav",          VOLUMEN_EFECTOS, false);
    cargar(FX_YA,              "ya.wav",              VOLUMEN_EFECTOS, false);
    cargar(FX_LANZAMIENTO,     "lanzamiento.wav",     VOLUMEN_EFECTOS, false);
    cargar(FX_IMPACTO_BOTELLA, "impacto_botella.wav", VOLUMEN_EFECTOS, false);
    cargar(FX_BOTELLA_FALLADA, "botella_fallada.wav", VOLUMEN_EFECTOS * 0.7, false);
    cargar(FX_HUECO,           "hueco.wav",           VOLUMEN_EFECTOS, false);
    cargar(FX_PREMIO,          "premio.wav",          VOLUMEN_EFECTOS, false);
    cargar(FX_RAPIDIN_FIN,     "rapidin_fin.wav",     VOLUMEN_EFECTOS, false);
    cargar(FX_CHOQUE,          "choque.wav",          VOLUMEN_EFECTOS, false);
    cargar(FX_VICTORIA,        "victoria.wav",        VOLUMEN_EFECTOS, false);
    cargar(FX_DERROTA,         "derrota.wav",         VOLUMEN_EFECTOS, false);
    // Nivel 2: algunos efectos se reciclan del nivel 1 y otros son nuevos (disparo, alarma, aturdido).
    cargar(FX_DISPARO,         "disparo.wav",         VOLUMEN_EFECTOS, false);
    cargar(FX_RECOGER,         "premio.wav",          VOLUMEN_EFECTOS * 0.8, false);
    cargar(FX_ALARMA,          "alarma.wav",          VOLUMEN_EFECTOS, false);
    cargar(FX_GOLPE,           "impacto_botella.wav", VOLUMEN_EFECTOS, false);
    cargar(FX_GUARDIA_ELIMINADO, "hueco.wav",         VOLUMEN_EFECTOS, false);
    cargar(FX_ATURDIDO,        "aturdido.wav",        VOLUMEN_EFECTOS, false);

    // Voces sintetizadas (no son grabaciones de ninguna película).
    cargar(VOZ_HASTA_LA_VISTA, "voz_hasta_la_vista.wav", 1.0, false);
    cargar(VOZ_VOLVERE,        "voz_ill_be_back.wav",    1.0, false);
    cargar(RISA_VILLANO,       "risa_villano.wav",       0.9, false);
    cargar(RISA_ANGEL,         "risa_angel.wav",         0.9, false);
    cargar(FRASE_VILLANO_1,    "frase_villano_1.wav",    0.9, false);
    cargar(FRASE_VILLANO_2,    "frase_villano_2.wav",    0.9, false);

    // La música arranca sola al abrir el juego: el jugador no tiene que hacer nada.
    aplicarMusica();
}

void GestorAudio::cargar(Sonido id, const char *archivo, double volumen, bool enBucle)
{
    QSoundEffect *efecto = new QSoundEffect(this);
    efecto->setSource(QUrl(QStringLiteral("qrc:/audio/") + QString::fromLatin1(archivo)));
    efecto->setVolume(volumen);
    if (enBucle)
        efecto->setLoopCount(QSoundEffect::Infinite);

    // Cuando el archivo termina de cargar, si alguien pidió sonar, suena en ese momento.
    connect(efecto, &QSoundEffect::statusChanged, this, [this, id]() { alCambiarEstado(id); });
    sonidos[id] = efecto;
}

bool GestorAudio::esMusica(Sonido id)
{
    return id == MUSICA_NIVEL || id == MUSICA_RAPIDIN || id == MUSICA_MENU || id == MUSICA_NIVEL2;
}

void GestorAudio::alCambiarEstado(Sonido id)
{
    QSoundEffect *efecto = sonidos[id];

    if (efecto->status() == QSoundEffect::Error) {
        qWarning() << "No se pudo cargar el sonido" << efecto->source();
        pendiente[id] = false;
        return;
    }
    if (efecto->status() != QSoundEffect::Ready || !pendiente[id])
        return;

    pendiente[id] = false;
    if (!activo)
        return;

    if (esMusica(id)) {
        // La música solo suena si sigue siendo la pista que se pidió.
        if (pistaDe(id) == musicaActual)
            efecto->play();
    } else if (reloj.elapsed() - pedidoEn[id] <= VIGENCIA_PEDIDO_MS) {
        efecto->play();
    }
}

void GestorAudio::reproducir(Sonido id)
{
    if (!activo)
        return;

    QSoundEffect *efecto = sonidos[id];
    if (efecto->status() == QSoundEffect::Ready) {
        efecto->play();
    } else if (efecto->status() == QSoundEffect::Loading) {
        pendiente[id] = true;
        pedidoEn[id] = reloj.elapsed();
    }
}

GestorAudio::Musica GestorAudio::pistaDe(Sonido id) const
{
    switch (id) {
    case MUSICA_MENU:    return Musica::Menu;
    case MUSICA_NIVEL:   return Musica::Nivel;
    case MUSICA_RAPIDIN: return Musica::Rapidin;
    case MUSICA_NIVEL2:  return Musica::Nivel2;
    default:             return Musica::Ninguna;
    }
}

// Una voz del villano suena como máximo cada 3,5 s (si no, sería un parloteo continuo).
void GestorAudio::hablarVillano(Sonido id)
{
    const qint64 ahora = reloj.elapsed();
    if (ahora - ultimaVozVillano < 3500)
        return;
    ultimaVozVillano = ahora;
    reproducir(id);
}

void GestorAudio::musicaMenu()   { enNivel2 = false; cambiarMusica(Musica::Menu); }
void GestorAudio::musicaNivel1() { enNivel2 = false; cambiarMusica(Musica::Nivel); }
void GestorAudio::musicaNivel2() { enNivel2 = true;  cambiarMusica(Musica::Nivel2); }
void GestorAudio::silencio()     { cambiarMusica(Musica::Ninguna); }

void GestorAudio::detener(Sonido id)
{
    pendiente[id] = false;
    sonidos[id]->stop();
}

void GestorAudio::cambiarMusica(Musica nueva)
{
    musicaActual = nueva;
    aplicarMusica();
}

// Deja sonando solo la pista que corresponde (o ninguna).
void GestorAudio::aplicarMusica()
{
    detener(MUSICA_NIVEL);
    detener(MUSICA_RAPIDIN);
    detener(MUSICA_MENU);
    detener(MUSICA_NIVEL2);

    if (!activo)
        return;

    switch (musicaActual) {
    case Musica::Menu:    reproducir(MUSICA_MENU); break;
    case Musica::Nivel:   reproducir(MUSICA_NIVEL); break;
    case Musica::Rapidin: reproducir(MUSICA_RAPIDIN); break;
    case Musica::Nivel2:  reproducir(MUSICA_NIVEL2); break;
    case Musica::Ninguna: break;
    }
}

void GestorAudio::setActivo(bool nuevoEstado)
{
    if (nuevoEstado == activo)
        return;

    activo = nuevoEstado;

    if (!activo) {
        for (int i = 0; i < TOTAL_SONIDOS; ++i)
            detener(static_cast<Sonido>(i));
    } else {
        aplicarMusica();   // vuelve la música que corresponde al momento actual
    }
}

bool GestorAudio::estaActivo() const
{
    return activo;
}

void GestorAudio::procesarEvento(EventoJuego evento)
{
    switch (evento) {
    case EVENTO_NIVEL_INICIADO:
        detener(FX_VICTORIA);
        detener(FX_DERROTA);
        detener(FX_CHOQUE);
        {   // al iniciar o reiniciar vuelve la música del nivel que corresponde
            const Musica propia = enNivel2 ? Musica::Nivel2 : Musica::Nivel;
            if (musicaActual != propia)
                cambiarMusica(propia);
        }
        break;

    case EVENTO_CUENTA_REGRESIVA:
        reproducir(FX_CUENTA);
        break;
    case EVENTO_YA:
        reproducir(FX_YA);
        break;
    case EVENTO_CAMBIO_CARRIL:
        reproducir(FX_CARRIL);
        break;
    case EVENTO_LANZAMIENTO_BOTELLA:
        reproducir(FX_LANZAMIENTO);
        hablarVillano(RISA_ANGEL);
        break;
    case EVENTO_IMPACTO_BOTELLA:
        reproducir(FX_IMPACTO_BOTELLA);
        hablarVillano(RISA_ANGEL);
        break;
    case EVENTO_BOTELLA_FALLADA:
        reproducir(FX_BOTELLA_FALLADA);
        break;
    case EVENTO_CAIDA_HUECO:
        reproducir(FX_HUECO);
        break;

    case EVENTO_PREMIO:
        reproducir(FX_PREMIO);
        if (musicaActual != Musica::Rapidin)    // el rapidín tiene su propia música, más veloz
            cambiarMusica(Musica::Rapidin);
        break;
    case EVENTO_RAPIDIN_FIN:
        reproducir(FX_RAPIDIN_FIN);
        if (musicaActual == Musica::Rapidin)
            cambiarMusica(Musica::Nivel);
        break;

    case EVENTO_CHOQUE_FATAL:
        cambiarMusica(Musica::Ninguna);         // silencio dramático antes del choque
        reproducir(FX_CHOQUE);
        break;
    case EVENTO_NIVEL_COMPLETADO:
        cambiarMusica(Musica::Ninguna);
        reproducir(FX_VICTORIA);
        break;
    case EVENTO_NIVEL_PERDIDO:
        cambiarMusica(Musica::Ninguna);
        reproducir(FX_DERROTA);
        // "I will be back": entra un instante después para que no se pise con el sonido de derrota.
        QTimer::singleShot(450, this, [this]() { reproducir(VOZ_VOLVERE); });
        break;

    // nivel 2
    case EVENTO_DISPARO:
        reproducir(FX_DISPARO);
        if (!sonidos[VOZ_HASTA_LA_VISTA]->isPlaying())      // cada disparo, sin encimarse a sí misma
            reproducir(VOZ_HASTA_LA_VISTA);
        break;
    case EVENTO_RECOGER_OBJETO:   reproducir(FX_RECOGER); break;
    case EVENTO_ALARMA:           reproducir(FX_ALARMA); hablarVillano(RISA_VILLANO); break;
    case EVENTO_GOLPE_JUGADOR:    reproducir(FX_GOLPE); hablarVillano(RISA_VILLANO); break;
    case EVENTO_VILLANO_VE:       hablarVillano((turnoFrase++ % 2) ? FRASE_VILLANO_2 : FRASE_VILLANO_1); break;
    case EVENTO_GUARDIA_ELIMINADO: reproducir(FX_GUARDIA_ELIMINADO); break;
    case EVENTO_VILLANO_ATURDIDO: reproducir(FX_ATURDIDO); break;
    case EVENTO_PUERTA_ABIERTA:   reproducir(FX_PREMIO); break;

    // nivel 1, modo difícil (se reciclan sonidos que ya existen)
    case EVENTO_DINAMITA_IMPACTO: reproducir(FX_CHOQUE); hablarVillano(RISA_ANGEL); break;
    case EVENTO_ANGEL_CONGELADO:  reproducir(FX_ATURDIDO); break;
    }
}
