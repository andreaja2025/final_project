#ifndef GESTORAUDIO_H
#define GESTORAUDIO_H

#include <QElapsedTimer>
#include <QObject>
#include <QSoundEffect>

#include "EventoJuego.h"

// Capa de audio: traduce los eventos del juego (EventoJuego) en música y efectos de sonido.
// No conoce las reglas del nivel; solo reacciona a lo que Nivel informa.
//
// Interruptor: el audio se puede activar/desactivar con setActivo(). El juego lo crea
// siempre activo; si más adelante se agrega una opción se espera agregar la opción "silenciar"
class GestorAudio : public QObject
{
    Q_OBJECT

public:
    explicit GestorAudio(bool activo = true, QObject *parent = nullptr);

    void setActivo(bool activo);
    bool estaActivo() const;

    void procesarEvento(EventoJuego evento);

    // La pantalla que se está mostrando decide la música (la llama MainWindow).
    void musicaMenu();       // menú, selección de dificultad y pantallas de carga
    void musicaNivel1();
    void musicaNivel2();
    void silencio();

private:
    enum Sonido {
        MUSICA_NIVEL, MUSICA_RAPIDIN, MUSICA_MENU, MUSICA_NIVEL2,
        FX_CARRIL, FX_CUENTA, FX_YA, FX_LANZAMIENTO, FX_IMPACTO_BOTELLA, FX_BOTELLA_FALLADA,
        FX_HUECO, FX_PREMIO, FX_RAPIDIN_FIN, FX_CHOQUE, FX_VICTORIA, FX_DERROTA,
        FX_DISPARO, FX_RECOGER, FX_ALARMA, FX_GOLPE, FX_GUARDIA_ELIMINADO, FX_ATURDIDO,
        VOZ_HASTA_LA_VISTA, VOZ_VOLVERE, RISA_VILLANO, RISA_ANGEL, FRASE_VILLANO_1, FRASE_VILLANO_2,
        TOTAL_SONIDOS
    };

    enum class Musica { Ninguna, Menu, Nivel, Rapidin, Nivel2 };

    QSoundEffect *sonidos[TOTAL_SONIDOS];
    bool pendiente[TOTAL_SONIDOS];
    qint64 pedidoEn[TOTAL_SONIDOS];
    QElapsedTimer reloj;
    bool activo;
    bool enNivel2 = false;             // el nivel en curso es el 2 (para elegir su música al reiniciar)
    qint64 ultimaVozVillano = -100000; // para que el villano no hable sin parar
    int turnoFrase = 0;
    Musica musicaActual;               // pista que debe sonar (aunque el audio esté apagado)

    void cargar(Sonido id, const char *archivo, double volumen, bool enBucle);
    void reproducir(Sonido id);
    void detener(Sonido id);
    void alCambiarEstado(Sonido id);
    void cambiarMusica(Musica nueva);
    void aplicarMusica();
    void hablarVillano(Sonido id);
    static bool esMusica(Sonido id);
    Musica pistaDe(Sonido id) const;
};

#endif // GESTORAUDIO_H
