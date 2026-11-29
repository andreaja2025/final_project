#ifndef NIVEL_H
#define NIVEL_H

#include <random>
#include "Entidades.h"
#include "EventoJuego.h"
#include "Guardia.h"
#include "PersonajePrincipal.h"
#include "Anciano.h"
#include "ObjetosEstaticos.h"
#include "ObjetosArmas.h"
#include "Guardia.h"

enum EstadoNivel {
    PREPARACION,
    JUGANDO,
    COMPLETADO,
    PERDIDO
};

enum MotivoDerrota {
    SIN_DERROTA,
    VIDAS_AGOTADAS,
    OBSTACULO_ESTATICO
};

// Nivel activo ( el Nivel 1: moto de 3 carriles). Contiene (composición) las
// entidades de la partida y coordina las reglas: generación, colisiones, victoria/derrota.

class Nivel
{
public:
    static constexpr int MAX_ESTATICOS = 6;   // obstáculos + premios
    static constexpr int MAX_ARMAS = 8;       // huecos + botellas
    static constexpr int MAX_EVENTOS = 16;    // eventos pendientes por ciclo
    static constexpr int MAX_GUARDIAS = 3;
    static constexpr int MAX_ARTEFACTOS = 8;
    static constexpr int FILAS_MAPA = 13;
    static constexpr int COLUMNAS_MAPA = 25;
    static constexpr int TAMANO_CELDA = 48;

protected:
    PersonajePrincipal jugador;
    double tiempo;                 // Tiempo de supervivencia transcurrido (máx. duracionNivel).
    EstadoNivel estado;

private:
    MotivoDerrota motivoDerrota;

    Anciano anciano;
    ObjetosEstaticos estaticos[MAX_ESTATICOS];   // Cajas, conos, llantas y premios.
    ObjetosArmas armas[MAX_ARMAS];               // Huecos y botellas.

    //____________________Nivel 2______________
    int numeroNivel;
    unsigned char mapa[FILAS_MAPA][COLUMNAS_MAPA];
    Guardia guardias[MAX_GUARDIAS];
    ObjetosEstaticos artefactos[MAX_ARTEFACTOS];
    double tiempoRestante;
    //___________________________________________


    double tiempoPreparacion;      // Cuenta regresiva restante.
    double duracionPreparacion;
    double duracionNivel;
    double centroCarril[3];        // Y central de cada carril.
    double velocidadBase;          // Velocidad de scroll al inicio (px/s).
    double velocidadMaxima;        // Velocidad de scroll al final (px/s).
    double distanciaRecorrida;
    bool colisionFatalEnCurso;
    double tiempoRestanteImpacto;

    // El generador de objetos trabaja por distancia recorrida (no por tiempo),
    // así la separación entre objetos es constante aunque aumente la velocidad.
    double distanciaObstaculo, separacionObstaculo;
    double distanciaHueco, separacionHueco;
    double distanciaPremio, separacionPremio;

    std::mt19937 generador;

    // Cola de eventos para la capa de presentación (sonido). Nivel solo informa qué
    // pasó; no sabe nada de audio ni de Qt.
    EventoJuego eventos[MAX_EVENTOS];
    int numEventos;
    int segundoCuentaAnterior;
    bool rapidinAnterior;

    void registrarEvento(EventoJuego evento);
    void procesarActualizacion(double dt);

    int numeroAleatorio(int minimo, int maximo);
    int carrilDe(const Entidades *e) const;
    int elegirCarrilLibre(bool exigirSinObstaculoCerca);
    double velocidadActual() const;
    double progreso() const;

    void revisarBotellas();
    void generarObstaculo();
    void generarHueco();
    void generarPremio();
    void lanzarBotella();
    void verificarColisiones();
    void actualizarNivel1(double dt);

    //_____________________Nivel 2_____________
    void actualizarNivel2(double dt);
    bool hayPared(const Entidades *e) const;
    //_________________________________________


public:
    Nivel();
    virtual ~Nivel();

    Nivel(const Nivel&) = delete;
    Nivel& operator=(const Nivel&) = delete;

    virtual void cargar();
    void cargarNivel2();
    virtual void actualizar(double dt);
    virtual void entradas(int tecla);
    virtual bool completado() const;
    virtual bool nocompletado() const;

    EstadoNivel getEstado() const;
    MotivoDerrota getMotivoDerrota() const;

    double getTiempo() const;
    double getTiempoPreparacion() const;
    double getDuracionNivel() const;
    double getDistanciaRecorrida() const;
    double getVelocidadScroll() const;
    double getCentroCarril(int carril) const;

    PersonajePrincipal *getJugador();
    const PersonajePrincipal *getJugador() const;
    Anciano *getAnciano();
    const Anciano *getAnciano() const;

    // Casillas de los arreglos (activas o libres). La capa visual crea un sprite por casilla.
    const ObjetosEstaticos &getEstatico(int indice) const;
    const ObjetosArmas &getArma(int indice) const;

    //____________Nuevo Nivel 2__________________
    int getNumeroNivel() const;
    double getTiempoRestante() const;
    int getCeldaMapa(int fila, int columna) const;
    const Guardia &getGuardia(int indice) const;
    const ObjetosEstaticos &getArtefacto(int indice) const;
    //____________Nuevo Nivel 2___________________

    // Eventos ocurridos desde la última limpieza (0 .. getNumEventos()-1).
    int getNumEventos() const;
    EventoJuego getEvento(int indice) const;
    void limpiarEventos();

    //___________________NIVEL 2____________________




};

#endif // NIVEL_H
