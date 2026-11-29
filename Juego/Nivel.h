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
#include "Enemigointeligente.h"

enum EstadoNivel {
    PREPARACION,
    JUGANDO,
    COMPLETADO,
    PERDIDO
};

enum MotivoDerrota {
    SIN_DERROTA,
    VIDAS_AGOTADAS,
    OBSTACULO_ESTATICO,
    TIEMPO_AGOTADO,      // nivel 2: se acabó el tiempo
    CAPTURADO            // nivel 2: lo atrapó Aureliano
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

    // Valores del nivel 2. Si se siente muy fácil o muy difícil se cambian acá.
    static constexpr double VELOCIDAD_JUGADOR_N2 = 130.0;    // px/s
    static constexpr double VELOCIDAD_BALA = 420.0;          // px/s
    static constexpr double TAMANO_BALA = 10.0;
    static constexpr double TIEMPO_INVULNERABLE = 1.5;       // después de que un guardia le quita una vida
    static constexpr double PENALIZACION_ALARMA = 10.0;      // segundos que la cámara le resta al tiempo
    static constexpr double DURACION_ALARMA = 3.0;           // lo que dura la alarma (también es el enfriamiento)
    static constexpr double FACTOR_VELOCIDAD_ALARMA = 1.5;   // cuánto se acelera el villano
    static constexpr double DURACION_ATURDIMIENTO = 3.0;     // lo que dura aturdido el villano con una bala
    static constexpr double FACTOR_VELOCIDAD_ATURDIDO = 0.4;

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

    // teclas que tiene presionadas y cosas que cambian mientras se juega el nivel 2
    int direccionEntradaX = 0, direccionEntradaY = 0;   // -1, 0 o 1
    int direccionDisparoX = 1, direccionDisparoY = 0;   // hacia dónde miró por última vez (para disparar)
    int entradaAnteriorX = 0, entradaAnteriorY = 0;     // lo último que llegó de las teclas, para saber cuál es la nueva
    double invulnerabilidad = 0.0;
    double tiempoAlarmaVillano = 0.0;
    double tiempoAturdimientoVillano = 0.0;
    double enfriamientoAlarma = 0.0;
    Enemigointeligente enemigo;     // Aureliano-Skynet: agente autónomo (percibe, razona, actúa y aprende)
    Entidades *villano = nullptr;   // apunta a "enemigo" mientras se juega el nivel 2
    double acumuladoAprendizaje = 0.0;
    static constexpr double PERIODO_APRENDIZAJE = 0.25;   // cada cuánto anota por dónde pasa el jugador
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
    void pasoNivel2(double dt);
    void moverJugadorNivel2(double dt);
    bool jugadorBloqueado();
    bool choqueConPuerta();
    void recogerArtefactos();
    void revisarGuardias();
    void revisarArmasNivel2();
    void revisarVillano();
    void activarAlarma();
    void reiniciarEstadoNivel2();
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
    const Enemigointeligente &getEnemigo() const;

    // entradas del nivel 2: dirección que se está presionando y disparo.
    // No hay diagonales, si vienen dos teclas a la vez se mueve según la última que se presionó.
    void moverJugador(int dx, int dy);
    void disparar();

    // Para el agente inteligente. Acá solo se revisa si atrapa al jugador o si una bala le pega,
    // y se llevan los tiempos de alarma y aturdimiento. El movimiento del villano lo hace el agente.
    void setVillano(Entidades *nuevoVillano);
    double getMultiplicadorVelocidadVillano() const;
    bool villanoAturdido() const;
    bool alarmaActiva() const;
    bool jugadorInvulnerable() const;
    //____________Nuevo Nivel 2___________________

    // Eventos ocurridos desde la última limpieza (0 .. getNumEventos()-1).
    int getNumEventos() const;
    EventoJuego getEvento(int indice) const;
    void limpiarEventos();

    //___________________NIVEL 2____________________




};

#endif // NIVEL_H
