#include "Nivel.h"

#include <cmath>
#include <algorithm>

namespace {
// Escena de 1280 x 720: paisaje arriba y carretera de 3 carriles de 120 px.
constexpr double X_JUGADOR = 100.0;
constexpr double ANCHO_JUGADOR = 110.0;
constexpr double ALTO_JUGADOR = 56.0;
constexpr double X_ANCIANO = 1060.0;
constexpr double X_APARICION = 1350.0;       // Fuera de pantalla, a la derecha.
constexpr double FACTOR_RAPIDIN_SCROLL = 1.6; // Velocidad del escenario con el premio.
constexpr double FACTOR_RAPIDIN_TIEMPO = 1.5; // El trayecto "avanza" más rápido.
constexpr double SEPARACION_MINIMA = 300.0;   // Entre un obstáculo y cualquier objeto nuevo.

// Devuelve la primera casilla inactiva del arreglo, o nullptr si todas están en uso.
template <class T>
T *buscarLibre(T arreglo[], int cantidad)
{
    for (int i = 0; i < cantidad; ++i)
        if (!arreglo[i].estaActiva())
            return &arreglo[i];
    return nullptr;
}
}

Nivel::Nivel()
    : tiempo(0.0), estado(PREPARACION),
    motivoDerrota(SIN_DERROTA), numeroNivel(1), tiempoRestante(0.0),
    tiempoPreparacion(3.0), duracionPreparacion(3.0),
    duracionNivel(60.0), velocidadBase(300.0), velocidadMaxima(420.0),
    distanciaRecorrida(0.0), colisionFatalEnCurso(false), tiempoRestanteImpacto(0.0),
    distanciaObstaculo(0.0), separacionObstaculo(500.0),
    distanciaHueco(0.0), separacionHueco(1400.0),
    distanciaPremio(0.0), separacionPremio(2000.0),
    generador(std::random_device{}()),
    numEventos(0), segundoCuentaAnterior(0), rapidinAnterior(false)
{
    centroCarril[0] = 390.0;
    centroCarril[1] = 510.0;
    centroCarril[2] = 630.0;
    for (int f = 0; f < FILAS_MAPA; ++f)
        for (int c = 0; c < COLUMNAS_MAPA; ++c)
            mapa[f][c] = 0;
}

Nivel::~Nivel()
{
    // Nada que liberar: todo vive en arreglos del propio Nivel.
}

// Deja el nivel en un estado completamente limpio (se usa también para reiniciar).
void Nivel::cargar()
{
    numeroNivel = 1;
    for (int i = 0; i < MAX_ESTATICOS; ++i)
        estaticos[i].desactivar();
    for (int i = 0; i < MAX_ARMAS; ++i)
        armas[i].liberar();

    tiempo = 0.0;
    tiempoPreparacion = duracionPreparacion;
    distanciaRecorrida = 0.0;
    colisionFatalEnCurso = false;
    tiempoRestanteImpacto = 0.0;
    distanciaObstaculo = 0.0;
    distanciaHueco = 0.0;
    distanciaPremio = 0.0;
    separacionObstaculo = 500.0;
    separacionHueco = 1400.0;
    separacionPremio = 2000.0;
    tiempoJugado = 0.0;
    lanzamientos = 0;
    distanciaPistola = 0.0;
    separacionPistola = 2400.0;
    // En modo difícil el recorrido arranca más rápido y termina mucho más rápido.
    velocidadBase = modoDificil ? 340.0 : 300.0;
    velocidadMaxima = modoDificil ? 660.0 : 420.0;
    motivoDerrota = SIN_DERROTA;
    estado = PREPARACION;
    numEventos = 0;
    segundoCuentaAnterior = 0;
    rapidinAnterior = false;

    double yTop[3];
    for (int i = 0; i < 3; ++i)
        yTop[i] = centroCarril[i] - ALTO_JUGADOR / 2.0;

    jugador.reiniciar(X_JUGADOR, yTop, ANCHO_JUGADOR, ALTO_JUGADOR);
    anciano.reiniciar(X_ANCIANO, 0.0, 90.0, 100.0, 3.5);
    anciano.setCentrosCarril(centroCarril);
    registrarEvento(EVENTO_NIVEL_INICIADO);
}

void Nivel::cargarNivel2()
{
    // 1 = pared, 0 = pasillo. Son cuartos conectados por pasillos (no un laberinto de una sola
    // línea): el inicio (abajo a la izquierda) solo sale por el pasillo del péndulo, y el cuarto de
    // Gabo (arriba a la derecha) solo se entra por la puerta.
    static const char *diseno[FILAS_MAPA] = {
        "1111111111111111111111111",
        "1000000011100000111110001",
        "1000000000000000111110001",
        "1000000001100000111110001",
        "1110111101100000111111011",
        "1110111000100000000000001",
        "1000001101111011110000001",
        "1110111101111011110000001",
        "1110111111111011111110111",
        "1000000110000000001000001",
        "1000000110000000000000001",
        "1000000110000000001000001",
        "1111111111111111111111111"
    };

    numeroNivel = 2;
    for (int f = 0; f < FILAS_MAPA; ++f)
        for (int c = 0; c < COLUMNAS_MAPA; ++c)
            mapa[f][c] = (diseno[f][c] == '1') ? 1 : 0;

    for (int i = 0; i < MAX_ARMAS; ++i)
        armas[i].liberar();
    for (int i = 0; i < MAX_GUARDIAS; ++i)
        guardias[i].desactivar();
    for (int i = 0; i < MAX_ARTEFACTOS; ++i)
        artefactos[i].desactivar();

    tiempo = 0.0;
    tiempoPreparacion = duracionPreparacion;
    tiempoRestante = TIEMPO_NIVEL_2;
    colisionFatalEnCurso = false;
    motivoDerrota = SIN_DERROTA;
    estado = PREPARACION;
    numEventos = 0;
    segundoCuentaAnterior = 0;

    const double T = TAMANO_CELDA;

    // Jugador (30x30, centrado en su celda): cuarto de inicio, abajo a la izquierda.
    jugador.reiniciarLibre(1 * T + 9, 10 * T + 9, 30.0, 30.0);

    // Guardias (30x30): cada uno patrulla de arriba abajo una columna de un cuarto de 3 filas.
    // Hay que cruzar su columna a tiempo (o dispararles con la pistola).
    guardias[0].crear(5 * T + 9, 1 * T + 9, 30.0, 30.0, 1 * T + 9, 3 * T + 9, false);     // cuarto B
    guardias[1].crear(15 * T + 9, 9 * T + 9, 30.0, 30.0, 9 * T + 9, 11 * T + 9, false);   // cuarto D
    guardias[2].crear(20 * T + 9, 5 * T + 9, 30.0, 30.0, 5 * T + 9, 7 * T + 9, false);    // cuarto F

    // Objetos (24x24, centrados en su celda). Ruta pensada: pistola junto al inicio ->
    // péndulo -> hoja y guardia en el cuarto B -> código al fondo de un callejón con otro péndulo
    // -> hoja bajo la cámara del centro -> hojas abajo (hay 4, se necesitan 3) -> puerta -> Gabo.
    artefactos[0].crearPistola(5 * T + 12, 10 * T + 12, 24.0, 24.0);
    artefactos[1].crearCodigo(8 * T + 12, 7 * T + 12, 24.0, 24.0);
    artefactos[2].crearHoja(2 * T + 12, 1 * T + 12, 24.0, 24.0);
    artefactos[3].crearHoja(11 * T + 12, 1 * T + 12, 24.0, 24.0);
    artefactos[4].crearHoja(9 * T + 12, 11 * T + 12, 24.0, 24.0);
    artefactos[5].crearHoja(22 * T + 12, 11 * T + 12, 24.0, 24.0);
    artefactos[6].crearPuerta(22 * T + 4, 4 * T + 4, 40.0, 40.0);
    artefactos[7].crearGabo(22 * T + 9, 2 * T + 4, 30.0, 40.0);

    // Trampas. Péndulos: cuelgan del techo de un pasillo vertical de 1 celda y cruzan una "barra"
    // horizontal; hay que atravesar justo cuando la bola está lejos (longitud 100, hitbox 20).
    // Las cámaras están en el centro de dos cuartos grandes y su campo de visión no atraviesa muros.
    armas[0].crearCuchilla(3 * T + T / 2.0, 5 * T - 12.0, 100.0, 20.0, 20.0, 0.0);    // pasillo de salida
    armas[1].crearCuchilla(8 * T + T / 2.0, 4 * T - 12.0, 100.0, 20.0, 20.0, 0.9);    // protege el código
    armas[2].crearCamara(13 * T + T / 2.0, 3 * T + T / 2.0, 150.0);                   // cuarto del centro
    armas[3].crearCamara(21 * T, 6 * T + T / 2.0, 140.0);                             // antesala de la puerta

    // Aureliano-Skynet: parte en el cuarto de abajo a la derecha y aprende por dónde pasa Terminator.
    // La puerta cuenta como muro para él hasta que se abra.
    unsigned char mapaAgente[FILAS_MAPA][COLUMNAS_MAPA];
    for (int f = 0; f < FILAS_MAPA; ++f)
        for (int c = 0; c < COLUMNAS_MAPA; ++c)
            mapaAgente[f][c] = mapa[f][c];
    mapaAgente[4][22] = 1;
    enemigo.reiniciar(22 * T + 9, 10 * T + 9, 30.0, 30.0, mapaAgente, T);
    villano = &enemigo;
    acumuladoAprendizaje = 0.0;

    reiniciarEstadoNivel2();
    villanoVeiaJugador = false;
    registrarEvento(EVENTO_NIVEL_INICIADO);
}

double Nivel::progreso() const
{
    return duracionNivel > 0.0 ? std::fmin(1.0, tiempo / duracionNivel) : 1.0;
}

// El ritmo (velocidad del escenario y frecuencia de lanzamientos) depende de cuánto lleva jugando
// el usuario, no del reloj: en modo difícil la dinamita puede sumar tiempo al reloj y el nivel no
// por eso se vuelve más lento, y el rapidín no lo acelera más.
double Nivel::progresoRitmo() const
{
    if (!modoDificil)
        return progreso();
    return duracionNivel > 0.0 ? std::fmin(1.0, tiempoJugado / duracionNivel) : 1.0;
}

void Nivel::setModoDificil(bool dificil) { modoDificil = dificil; }
bool Nivel::esModoDificil() const { return modoDificil; }

double Nivel::velocidadActual() const
{
    const double base = velocidadBase + (velocidadMaxima - velocidadBase) * progresoRitmo();
    const bool rapidin = jugador.getEstado() == RAPIDIN;
    return rapidin ? base * FACTOR_RAPIDIN_SCROLL : base;
}

void Nivel::registrarEvento(EventoJuego evento)
{
    if (numEventos < MAX_EVENTOS)
        eventos[numEventos++] = evento;
}

int Nivel::getNumEventos() const { return numEventos; }

EventoJuego Nivel::getEvento(int indice) const { return eventos[indice]; }

void Nivel::limpiarEventos() { numEventos = 0; }

// Envoltorio: ejecuta la actualización y avisa de los cambios de estado del nivel.
void Nivel::actualizar(double dt)
{
    const EstadoNivel antes = estado;
    procesarActualizacion(dt);

    if (antes == estado)
        return;
    if (antes == PREPARACION && estado == JUGANDO)
        registrarEvento(EVENTO_YA);
    else if (estado == COMPLETADO)
        registrarEvento(EVENTO_NIVEL_COMPLETADO);
    else if (estado == PERDIDO)
        registrarEvento(EVENTO_NIVEL_PERDIDO);
}

void Nivel::procesarActualizacion(double dt)
{
    if (dt <= 0.0 || estado == COMPLETADO || estado == PERDIDO)
        return;

    if (estado == PREPARACION) {
        // Cuenta regresiva: se puede cambiar de carril, pero no corre el
        // tiempo de supervivencia, no se generan objetos y no hay colisiones.
        jugador.actualizar(dt);
        tiempoPreparacion -= dt;
        if (tiempoPreparacion <= 0.0) {
            tiempoPreparacion = 0.0;
            estado = JUGANDO;
        } else {
            // Un pitido por cada número de la cuenta regresiva (3, 2, 1).
            const int segundo = std::max(1, int(std::ceil(tiempoPreparacion)));
            if (segundo != segundoCuentaAnterior) {
                segundoCuentaAnterior = segundo;
                registrarEvento(EVENTO_CUENTA_REGRESIVA);
            }
        }
        return;
    }

    if (numeroNivel == 2)
        actualizarNivel2(dt);
    else
        actualizarNivel1(dt);
}

void Nivel::actualizarNivel1(double dt)
{
    // Durante el impacto fatal se congela el mundo y solo avanza el retroceso
    // físico de Terminator. La derrota se declara al terminar la animación.
    if (colisionFatalEnCurso) {
        jugador.actualizar(dt);
        tiempoRestanteImpacto -= dt;
        if (tiempoRestanteImpacto <= 0.0) {
            colisionFatalEnCurso = false;
            jugador.morir();
            motivoDerrota = OBSTACULO_ESTATICO;
            estado = PERDIDO;
        }
        return;
    }

    if (!jugador.estaActiva()) {
        estado = PERDIDO;
        return;
    }

    jugador.actualizar(dt);

    const bool rapidinAhora = jugador.getEstado() == RAPIDIN;
    if (rapidinAnterior && !rapidinAhora)
        registrarEvento(EVENTO_RAPIDIN_FIN);
    rapidinAnterior = rapidinAhora;

    const double velocidad = velocidadActual();
    const bool rapidin = jugador.getEstado() == RAPIDIN;

    distanciaRecorrida += velocidad * dt;
    tiempoJugado += dt;
    // En modo difícil el rapidín no acelera el reloj: el tiempo corre igual para todos.
    tiempo += dt * ((rapidin && !modoDificil) ? FACTOR_RAPIDIN_TIEMPO : 1.0);

    // Dificultad creciente: el Ángel lanza más seguido y con arcos más rápidos.
    const double ritmo = progresoRitmo();
    if (modoDificil) {
        anciano.setTiempoEntreLanzamiento(3.0 - 1.0 * ritmo);
        anciano.setTiempoVuelo(1.15 - 0.35 * ritmo);
    } else {
        anciano.setTiempoEntreLanzamiento(3.5 - 0.9 * ritmo);
        anciano.setTiempoVuelo(1.25 - 0.30 * ritmo);
    }
    anciano.percibir(jugador.getCarril(), dt);
    anciano.actualizar(dt);

    distanciaObstaculo += velocidad * dt;
    distanciaHueco += velocidad * dt;
    distanciaPremio += velocidad * dt;
    distanciaPistola += velocidad * dt;

    if (distanciaObstaculo >= separacionObstaculo)
        generarObstaculo();
    if (distanciaHueco >= separacionHueco)
        generarHueco();
    if (distanciaPremio >= separacionPremio)
        generarPremio();
    if (modoDificil && distanciaPistola >= separacionPistola)
        generarPistola();

    if (anciano.listoParaLanzar())
        lanzarBotella();

    // Lo que viaja con la carretera recibe su velocidad; las botellas vuelan solas (parábola).
    for (int i = 0; i < MAX_ESTATICOS; ++i) {
        ObjetosEstaticos &objeto = estaticos[i];
        if (!objeto.estaActiva())
            continue;
        objeto.setVelocidad(-velocidad, 0.0);
        objeto.actualizar(dt);
    }
    for (int i = 0; i < MAX_ARMAS; ++i) {
        ObjetosArmas &arma = armas[i];
        if (!arma.estaActiva())
            continue;
        if (arma.viajaConCarretera())
            arma.setVelocidad(-velocidad, 0.0);      // las botellas, dinamitas y balas vuelan solas
        arma.actualizar(dt);
    }

    verificarColisiones();
    revisarBalasNivel1();
    revisarBotellas();

    // Si comenzó el retroceso fatal, no se continúa avanzando el mundo.
    if (colisionFatalEnCurso)
        return;

    // La derrota tiene prioridad sobre la victoria en el mismo ciclo.
    if (estado == JUGANDO && tiempo >= duracionNivel) {
        tiempo = duracionNivel;
        estado = COMPLETADO;
    }
}

void Nivel::entradas(int tecla)
{
    if (estado != PREPARACION && estado != JUGANDO)
        return;

    if (numeroNivel == 2) {
        if (tecla == ' ')
            disparar();
        return;
    }

    const int carrilAntes = jugador.getCarril();

    if (tecla == 'W' || tecla == 'w')
        jugador.CambiarDeCarril(-1);   // Carril superior.
    else if (tecla == 'S' || tecla == 's')
        jugador.CambiarDeCarril(1);    // Carril inferior.

    if (jugador.getCarril() != carrilAntes)
        registrarEvento(EVENTO_CAMBIO_CARRIL);
}

int Nivel::numeroAleatorio(int minimo, int maximo)
{
    return std::uniform_int_distribution<int>(minimo, maximo)(generador);
}

int Nivel::carrilDe(const Entidades *e) const
{
    int mejor = 0;
    double mejorDistancia = std::abs(e->getCentroY() - centroCarril[0]);
    for (int i = 1; i < 3; ++i) {
        const double d = std::abs(e->getCentroY() - centroCarril[i]);
        if (d < mejorDistancia) {
            mejorDistancia = d;
            mejor = i;
        }
    }
    return mejor;
}

// Elige un carril donde no haya aparecido hace poco otro objeto.
// Devuelve -1 si no se puede generar nada en este momento.
int Nivel::elegirCarrilLibre(bool exigirSinObstaculoCerca)
{
    bool ocupado[3] = {false, false, false};

    for (int i = 0; i < MAX_ESTATICOS; ++i) {
        const ObjetosEstaticos &objeto = estaticos[i];
        if (!objeto.estaActiva())
            continue;
        if (objeto.getX() < X_APARICION - SEPARACION_MINIMA)
            continue;                                   // Ya está lejos del punto de aparición.

        ocupado[carrilDe(&objeto)] = true;
        if (exigirSinObstaculoCerca && objeto.esObstaculo())
            return -1;                                  // Nunca dos obstáculos fatales juntos.
    }

    for (int i = 0; i < MAX_ARMAS; ++i) {
        const ObjetosArmas &arma = armas[i];
        if (!arma.estaActiva() || !arma.viajaConCarretera())
            continue;
        if (arma.getX() < X_APARICION - SEPARACION_MINIMA)
            continue;

        ocupado[carrilDe(&arma)] = true;
    }

    int libres[3];
    int cantidad = 0;
    for (int i = 0; i < 3; ++i)
        if (!ocupado[i])
            libres[cantidad++] = i;

    if (cantidad == 0)
        return -1;
    return libres[numeroAleatorio(0, cantidad - 1)];
}

void Nivel::generarObstaculo()
{
    const int carril = elegirCarrilLibre(true);
    if (carril < 0)
        return;                         // Se reintenta en el siguiente ciclo.

    ObjetosEstaticos *casilla = buscarLibre(estaticos, MAX_ESTATICOS);
    if (!casilla)
        return;                         // Sin casilla libre: también se reintenta.

    const auto tipo = static_cast<TipoObjetoEstatico>(numeroAleatorio(0, 2));   // CAJA, CONO o LLANTA
    double ancho = 54.0, alto = 50.0;
    if (tipo == CONO) { ancho = 36.0; alto = 56.0; }
    else if (tipo == LLANTA) { ancho = 52.0; alto = 52.0; }

    casilla->crearObstaculo(X_APARICION, centroCarril[carril] - alto / 2.0,
                            ancho, alto, tipo, carril);

    distanciaObstaculo = 0.0;
    separacionObstaculo = numeroAleatorio(760, 1000);
}

void Nivel::generarHueco()
{
    const int carril = elegirCarrilLibre(false);
    if (carril < 0)
        return;

    ObjetosArmas *casilla = buscarLibre(armas, MAX_ARMAS);
    if (!casilla)
        return;

    const double ancho = 76.0, alto = 28.0;
    casilla->crearHueco(X_APARICION, centroCarril[carril] - alto / 2.0, ancho, alto);

    distanciaHueco = 0.0;
    separacionHueco = numeroAleatorio(1900, 2500);
}

void Nivel::generarPremio()
{
    const int carril = elegirCarrilLibre(false);
    if (carril < 0)
        return;

    ObjetosEstaticos *casilla = buscarLibre(estaticos, MAX_ESTATICOS);
    if (!casilla)
        return;

    const double lado = 40.0;
    casilla->crearPremio(X_APARICION, centroCarril[carril] - lado / 2.0, lado, lado);

    distanciaPremio = 0.0;
    separacionPremio = numeroAleatorio(2200, 3000);
}

// Modo difícil: una pistola viaja con la carretera (como el premio) si Terminator no tiene balas.
void Nivel::generarPistola()
{
    distanciaPistola = 0.0;
    separacionPistola = numeroAleatorio(3000, 4200);
    if (jugador.getMunicion() > 0)
        return;                                  // ya tiene balas: no hace falta otra

    const int carril = elegirCarrilLibre(false);
    if (carril < 0)
        return;
    ObjetosEstaticos *casilla = buscarLibre(estaticos, MAX_ESTATICOS);
    if (!casilla)
        return;
    casilla->crearPistola(X_APARICION, centroCarril[carril] - 18.0, 52.0, 36.0);
}

void Nivel::lanzarBotella()
{
    ObjetosArmas *casilla = buscarLibre(armas, MAX_ARMAS);
    if (!casilla)
        return;                         // Sin casilla libre: se reintenta en el siguiente ciclo.

    // El Ángel apunta al carril que él decidió (puede anticiparse al jugador).
    const double objetivoX = jugador.getCentroX();
    const double objetivoY = centroCarril[anciano.getCarrilObjetivo()];

    // En modo difícil se alternan: botella, dinamita, botella, dinamita...
    const bool dinamita = modoDificil && (lanzamientos % 2 == 1);
    if (anciano.lanzarBotella(casilla, objetivoX, objetivoY, dinamita)) {
        ++lanzamientos;
        registrarEvento(EVENTO_LANZAMIENTO_BOTELLA);
    }
}

void Nivel::verificarColisiones()
{
    // 1) Obstáculos fijos: derrota inmediata (no es pérdida de vida).
    for (int i = 0; i < MAX_ESTATICOS; ++i) {
        ObjetosEstaticos &objeto = estaticos[i];
        if (!objeto.estaActiva() || !objeto.esObstaculo())
            continue;
        if (jugador.colisionaCon(&objeto)) {
            // El objeto aplica su efecto: choque inelástico que hace retroceder al personaje.
            objeto.colocarefect(&jugador);
            colisionFatalEnCurso = true;
            tiempoRestanteImpacto = ObjetosEstaticos::DURACION_IMPACTO;
            registrarEvento(EVENTO_CHOQUE_FATAL);
            motivoDerrota = OBSTACULO_ESTATICO;
            return;
        }
    }

    // 2) Lo que se recoge: el premio (rapidín) y la pistola (modo difícil).
    for (int i = 0; i < MAX_ESTATICOS; ++i) {
        ObjetosEstaticos &objeto = estaticos[i];
        if (!objeto.estaActiva() || !objeto.esRecogible())
            continue;
        if (jugador.colisionaCon(&objeto)) {
            const bool pistola = objeto.getTipo() == PISTOLA;
            objeto.colocarefect(&jugador);
            registrarEvento(pistola ? EVENTO_RECOGER_OBJETO : EVENTO_PREMIO);
        }
    }

    // 3) Botellas, dinamitas y huecos. La botella y el hueco quitan una vida; la dinamita no:
    //    le SUMA tiempo al reloj (hay que sobrevivir más segundos). Las balas son de Terminator.
    for (int i = 0; i < MAX_ARMAS; ++i) {
        ObjetosArmas &arma = armas[i];
        if (!arma.estaActiva() || arma.getTipo() == BALA || !jugador.colisionaCon(&arma))
            continue;

        if (arma.getTipo() == DINAMITA) {
            arma.colocarefect(&jugador);
            tiempo = std::max(0.0, tiempo - PENALIZACION_DINAMITA);
            anciano.registrarResultado(arma.getCarrilObjetivo(), true);
            registrarEvento(EVENTO_DINAMITA_IMPACTO);
            continue;
        }

        const bool botella = arma.esBotella();
        arma.colocarefect(&jugador);         // Se aplica una sola vez y se desactiva.
        if (botella) {
            anciano.registrarResultado(arma.getCarrilObjetivo(), true);
            registrarEvento(EVENTO_IMPACTO_BOTELLA);
        } else {
            registrarEvento(EVENTO_CAIDA_HUECO);
        }

        if (!jugador.estaActiva()) {
            motivoDerrota = VIDAS_AGOTADAS;
            estado = PERDIDO;
            return;
        }
    }
}

// Modo difícil: la bala de Terminator viaja hacia la derecha. Si cruza al Ángel (que está unos
// 60 px por encima del centro de su carril) lo congela unos segundos.
void Nivel::revisarBalasNivel1()
{
    for (int i = 0; i < MAX_ARMAS; ++i) {
        ObjetosArmas &arma = armas[i];
        if (!arma.estaActiva() || arma.getTipo() != BALA)
            continue;

        const bool alcanzaX = arma.getCentroX() >= anciano.getX()
                              && arma.getCentroX() <= anciano.getX() + anciano.getAncho();
        const bool alcanzaY = std::abs(arma.getCentroY() - anciano.getCentroY()) <= anciano.getAlto() / 2.0 + 60.0;
        if (alcanzaX && alcanzaY) {
            anciano.congelar(DURACION_CONGELADO);
            arma.desactivar();
            registrarEvento(EVENTO_ANGEL_CONGELADO);
        }
    }
}

// Una botella que termina su trayectoria sin golpear es un fallo del Ángel. Se cuenta una
// sola vez, cuando su casilla queda libre (reemplaza a la antigua limpieza con delete).
void Nivel::revisarBotellas()
{
    for (int i = 0; i < MAX_ARMAS; ++i) {
        ObjetosArmas &arma = armas[i];
        if (arma.estaActiva() || !arma.resultadoPorRegistrar())
            continue;

        arma.resultadoRegistrado();
        if (!arma.huboImpacto()) {
            anciano.registrarResultado(arma.getCarrilObjetivo(), false);
            registrarEvento(EVENTO_BOTELLA_FALLADA);
        }
    }
}

bool Nivel::completado() const { return estado == COMPLETADO; }
bool Nivel::nocompletado() const { return estado == PERDIDO; }
EstadoNivel Nivel::getEstado() const { return estado; }
MotivoDerrota Nivel::getMotivoDerrota() const { return motivoDerrota; }
double Nivel::getTiempo() const { return tiempo; }
double Nivel::getTiempoPreparacion() const { return tiempoPreparacion; }
double Nivel::getDuracionNivel() const { return duracionNivel; }
double Nivel::getDistanciaRecorrida() const { return distanciaRecorrida; }
double Nivel::getVelocidadScroll() const { return colisionFatalEnCurso ? 0.0 : velocidadActual(); }
double Nivel::getCentroCarril(int carril) const
{
    return (carril >= 0 && carril <= 2) ? centroCarril[carril] : centroCarril[1];
}
PersonajePrincipal *Nivel::getJugador() { return &jugador; }
const PersonajePrincipal *Nivel::getJugador() const { return &jugador; }
Anciano *Nivel::getAnciano() { return &anciano; }
const Anciano *Nivel::getAnciano() const { return &anciano; }
const ObjetosEstaticos &Nivel::getEstatico(int indice) const { return estaticos[indice]; }
const ObjetosArmas &Nivel::getArma(int indice) const { return armas[indice]; }


int Nivel::getNumeroNivel() const { return numeroNivel; }
double Nivel::getTiempoRestante() const { return tiempoRestante; }
int Nivel::getCeldaMapa(int fila, int columna) const
{
    if (fila < 0 || fila >= FILAS_MAPA || columna < 0 || columna >= COLUMNAS_MAPA)
        return 1;
    return mapa[fila][columna];
}
const Guardia &Nivel::getGuardia(int indice) const { return guardias[indice]; }
const ObjetosEstaticos &Nivel::getArtefacto(int indice) const { return artefactos[indice]; }
const Enemigointeligente &Nivel::getEnemigo() const { return enemigo; }


// ---------------------- Nivel 2 ----------------------

void Nivel::reiniciarEstadoNivel2()
{
    direccionEntradaX = direccionEntradaY = 0;
    direccionDisparoX = 1;
    direccionDisparoY = 0;
    entradaAnteriorX = entradaAnteriorY = 0;
    invulnerabilidad = 0.0;
    tiempoAlarmaVillano = 0.0;
    tiempoAturdimientoVillano = 0.0;
    enfriamientoAlarma = 0.0;
}

// mira si la caja de la entidad toca alguna celda que sea pared
bool Nivel::hayPared(const Entidades *e) const
{
    const double T = TAMANO_CELDA;
    const int c0 = int(std::floor(e->getX() / T));
    const int c1 = int(std::floor((e->getX() + e->getAncho() - 1e-6) / T));
    const int f0 = int(std::floor(e->getY() / T));
    const int f1 = int(std::floor((e->getY() + e->getAlto() - 1e-6) / T));

    for (int f = f0; f <= f1; ++f)
        for (int c = c0; c <= c1; ++c)
            if (getCeldaMapa(f, c) != 0)
                return true;
    return false;
}

// Recorre el segmento cada 4 px: si pasa por una celda de muro no hay línea libre.
bool Nivel::lineaLibre(double x0, double y0, double x1, double y1) const
{
    const double dx = x1 - x0, dy = y1 - y0;
    const double largo = std::sqrt(dx * dx + dy * dy);
    const int pasos = int(largo / 4.0) + 1;
    const double T = TAMANO_CELDA;
    for (int i = 0; i <= pasos; ++i) {
        const double t = double(i) / pasos;
        if (getCeldaMapa(int((y0 + dy * t) / T), int((x0 + dx * t) / T)) != 0)
            return false;
    }
    return true;
}

// Lanza un rayo y devuelve hasta dónde llega antes del primer muro (máximo 'maximo').
double Nivel::distanciaLibre(double x, double y, double angulo, double maximo) const
{
    const double T = TAMANO_CELDA;
    const double ca = std::cos(angulo), sa = std::sin(angulo);
    for (double d = 0.0; d < maximo; d += 4.0)
        if (getCeldaMapa(int((y + sa * d) / T), int((x + ca * d) / T)) != 0)
            return std::max(0.0, d - 4.0);
    return maximo;
}

void Nivel::moverJugador(int dx, int dy)
{
    if (numeroNivel != 2)
        return;

    int nuevoX = (dx > 0) - (dx < 0);
    int nuevoY = (dy > 0) - (dy < 0);

    // Solo se mueve en una dirección a la vez. Si llegan las dos teclas gana la que se
    // presionó de última, y si ya estaban las dos se sigue en la dirección que llevaba.
    if (nuevoX != 0 && nuevoY != 0) {
        const bool xEsNueva = entradaAnteriorX == 0;
        const bool yEsNueva = entradaAnteriorY == 0;
        if (yEsNueva && !xEsNueva)
            nuevoX = 0;
        else if (xEsNueva && !yEsNueva)
            nuevoY = 0;
        else if (direccionEntradaX != 0)
            nuevoY = 0;
        else
            nuevoX = 0;
    }
    entradaAnteriorX = (dx > 0) - (dx < 0);
    entradaAnteriorY = (dy > 0) - (dy < 0);

    direccionEntradaX = nuevoX;
    direccionEntradaY = nuevoY;

    // la pistola dispara hacia donde se movió por última vez
    if (direccionEntradaX != 0 || direccionEntradaY != 0) {
        direccionDisparoX = direccionEntradaX;
        direccionDisparoY = direccionEntradaY;
    }
}

void Nivel::disparar()
{
    if (estado != JUGANDO || !jugador.estaActiva())
        return;

    // Nivel 1: solo en modo difícil, siempre hacia la derecha (hacia el Ángel).
    if (numeroNivel == 1) {
        if (!modoDificil || colisionFatalEnCurso)
            return;
        ObjetosArmas *bala = buscarLibre(armas, MAX_ARMAS);
        if (!bala || !jugador.gastarMunicion())
            return;
        bala->crearBala(jugador.getX() + jugador.getAncho(), jugador.getCentroY() - TAMANO_BALA / 2.0,
                        TAMANO_BALA, TAMANO_BALA, VELOCIDAD_BALA_N1, 0.0);
        registrarEvento(EVENTO_DISPARO);
        return;
    }

    ObjetosArmas *casilla = buscarLibre(armas, MAX_ARMAS);
    if (!casilla || !jugador.gastarMunicion())
        return;

    const double norma = std::sqrt(double(direccionDisparoX * direccionDisparoX
                                          + direccionDisparoY * direccionDisparoY));
    const double velX = direccionDisparoX / norma * VELOCIDAD_BALA;
    const double velY = direccionDisparoY / norma * VELOCIDAD_BALA;

    casilla->crearBala(jugador.getCentroX() - TAMANO_BALA / 2.0,
                       jugador.getCentroY() - TAMANO_BALA / 2.0,
                       TAMANO_BALA, TAMANO_BALA, velX, velY);
    registrarEvento(EVENTO_DISPARO);
}

// el dt se parte en pasos chicos para que nada atraviese una pared si un frame se demora
void Nivel::actualizarNivel2(double dt)
{
    dt = std::min(dt, 0.1);
    const int pasos = std::max(1, int(std::ceil(dt / 0.02)));
    const double h = dt / pasos;

    for (int i = 0; i < pasos && estado == JUGANDO; ++i)
        pasoNivel2(h);
}

void Nivel::pasoNivel2(double dt)
{
    if (!jugador.estaActiva()) {
        motivoDerrota = VIDAS_AGOTADAS;
        estado = PERDIDO;
        return;
    }

    tiempo += dt;
    tiempoRestante -= dt;
    invulnerabilidad = std::max(0.0, invulnerabilidad - dt);
    tiempoAlarmaVillano = std::max(0.0, tiempoAlarmaVillano - dt);
    tiempoAturdimientoVillano = std::max(0.0, tiempoAturdimientoVillano - dt);
    enfriamientoAlarma = std::max(0.0, enfriamientoAlarma - dt);

    if (tiempoRestante <= 0.0) {
        tiempoRestante = 0.0;
        motivoDerrota = TIEMPO_AGOTADO;
        estado = PERDIDO;
        return;
    }

    moverJugadorNivel2(dt);
    if (estado != JUGANDO)               // abrió la puerta, nivel completado
        return;

    for (int i = 0; i < MAX_GUARDIAS; ++i)
        if (guardias[i].estaActiva())
            guardias[i].actualizar(dt);
    for (int i = 0; i < MAX_ARMAS; ++i)
        if (armas[i].estaActiva())
            armas[i].actualizar(dt);

    // Agente autónomo: percibe al jugador (y la alarma), aprende y actúa (razona con Dijkstra).
    enemigo.setFactorVelocidad(tiempoAlarmaVillano > 0.0 ? FACTOR_VELOCIDAD_ALARMA : 1.0);
    enemigo.percibir(jugador.getCentroX(), jugador.getCentroY(), tiempoAlarmaVillano > 0.0);
    // Cuando el villano acaba de ver al jugador (flanco), suelta una frase.
    const bool veAhora = enemigo.veAlJugador();
    if (veAhora && !villanoVeiaJugador)
        registrarEvento(EVENTO_VILLANO_VE);
    villanoVeiaJugador = veAhora;
    acumuladoAprendizaje += dt;
    if (acumuladoAprendizaje >= PERIODO_APRENDIZAJE) {
        acumuladoAprendizaje -= PERIODO_APRENDIZAJE;
        enemigo.aprender();
    }
    enemigo.actualizar(dt);

    revisarGuardias();
    if (estado != JUGANDO)
        return;
    revisarArmasNivel2();
    if (estado != JUGANDO)
        return;
    revisarVillano();
}

// Se mueve en X y en Y por separado. Si el movimiento lo mete en una pared (o en la puerta
// cerrada) se devuelve ese eje.
void Nivel::moverJugadorNivel2(double dt)
{
    const double velX = direccionEntradaX * VELOCIDAD_JUGADOR_N2;
    const double velY = direccionEntradaY * VELOCIDAD_JUGADOR_N2;

    if (velX != 0.0) {
        jugador.setVelocidad(velX, 0.0);
        jugador.actualizar(dt);
        if (jugadorBloqueado()) {
            jugador.setVelocidad(-velX, 0.0);
            jugador.actualizar(dt);
        }
    }
    if (estado != JUGANDO)
        return;

    if (velY != 0.0) {
        jugador.setVelocidad(0.0, velY);
        jugador.actualizar(dt);
        if (jugadorBloqueado()) {
            jugador.setVelocidad(0.0, -velY);
            jugador.actualizar(dt);
        }
    }
    if (estado != JUGANDO)
        return;

    jugador.setVelocidad(velX, velY);    // para que la parte visual sepa hacia dónde va
    recogerArtefactos();
}

bool Nivel::jugadorBloqueado()
{
    return hayPared(&jugador) || choqueConPuerta();
}

// Si toca la puerta y tiene el código y las hojas se abre. Si no, la puerta se comporta como una
// pared. Devuelve true si sigue bloqueando el paso.
bool Nivel::choqueConPuerta()
{
    for (int i = 0; i < MAX_ARTEFACTOS; ++i) {
        ObjetosEstaticos &artefacto = artefactos[i];
        if (!artefacto.estaActiva() || artefacto.getTipo() != PUERTA)
            continue;
        if (!jugador.colisionaCon(&artefacto))
            continue;

        artefacto.colocarefect(&jugador);
        if (!artefacto.estaActiva()) {
            // La puerta se abrió: ahora también es pasillo para Aureliano. El nivel termina
            // cuando Terminator llega hasta Gabo y lo libera (ver recogerArtefactos).
            registrarEvento(EVENTO_PUERTA_ABIERTA);
            enemigo.setCelda(int(artefacto.getCentroY() / TAMANO_CELDA),
                             int(artefacto.getCentroX() / TAMANO_CELDA), 0);
            return false;
        }
        return true;
    }
    return false;
}

void Nivel::recogerArtefactos()
{
    for (int i = 0; i < MAX_ARTEFACTOS; ++i) {
        ObjetosEstaticos &artefacto = artefactos[i];
        if (!artefacto.estaActiva() || artefacto.getTipo() == PUERTA)
            continue;
        if (artefacto.getTipo() == GABO) {
            // Gabo solo se alcanza con la puerta abierta: liberarlo es ganar el nivel.
            if (!artefacto.fueRecogido() && jugador.colisionaCon(&artefacto)) {
                artefacto.colocarefect(&jugador);
                estado = COMPLETADO;
            }
            continue;
        }
        if (jugador.colisionaCon(&artefacto)) {
            artefacto.colocarefect(&jugador);
            registrarEvento(EVENTO_RECOGER_OBJETO);
        }
    }
}

// Si un guardia lo toca pierde una vida y queda invulnerable un ratico.
void Nivel::revisarGuardias()
{
    if (invulnerabilidad > 0.0)
        return;

    for (int i = 0; i < MAX_GUARDIAS; ++i) {
        if (!guardias[i].estaActiva() || !jugador.colisionaCon(&guardias[i]))
            continue;

        jugador.recibirDanio();
        invulnerabilidad = TIEMPO_INVULNERABLE;
        registrarEvento(EVENTO_GOLPE_JUGADOR);
        if (!jugador.estaActiva()) {
            motivoDerrota = VIDAS_AGOTADAS;
            estado = PERDIDO;
        }
        return;
    }
}

// Cuchillas, cámaras y balas, todas están en el arreglo de armas.
void Nivel::revisarArmasNivel2()
{
    for (int i = 0; i < MAX_ARMAS; ++i) {
        ObjetosArmas &arma = armas[i];
        if (!arma.estaActiva())
            continue;

        if (arma.getTipo() == CUCHILLA) {
            // El péndulo no desaparece al golpear: le quita una vida y Terminator queda
            // invulnerable un rato (igual que con los guardias), así se puede pasar.
            if (invulnerabilidad <= 0.0 && jugador.colisionaCon(&arma)) {
                jugador.recibirDanio();
                invulnerabilidad = TIEMPO_INVULNERABLE;
                registrarEvento(EVENTO_GOLPE_JUGADOR);
                if (!jugador.estaActiva()) {
                    motivoDerrota = VIDAS_AGOTADAS;
                    estado = PERDIDO;
                    return;
                }
            }
        } else if (arma.getTipo() == CAMARA) {
            // La cámara solo ve si el rayo hasta Terminator no topa con un muro.
            if (enfriamientoAlarma <= 0.0 && arma.detecta(&jugador)
                && lineaLibre(arma.getXPivote(), arma.getYPivote(),
                              jugador.getCentroX(), jugador.getCentroY())) {
                activarAlarma();
                if (estado != JUGANDO)
                    return;
            }
        } else if (arma.getTipo() == BALA) {
            if (hayPared(&arma)) {
                arma.desactivar();
                continue;
            }

            bool impacto = false;
            for (int g = 0; g < MAX_GUARDIAS && !impacto; ++g) {
                if (guardias[g].estaActiva() && arma.colisionaCon(&guardias[g])) {
                    guardias[g].recibirDisparo();
                    arma.desactivar();
                    impacto = true;
                    if (!guardias[g].estaVivo())
                        registrarEvento(EVENTO_GUARDIA_ELIMINADO);
                }
            }
            // al villano no lo mata, solo lo aturde
            if (!impacto && villano && villano->estaActiva() && arma.colisionaCon(villano)) {
                tiempoAturdimientoVillano = DURACION_ATURDIMIENTO;
                enemigo.aturdir(DURACION_ATURDIMIENTO);
                registrarEvento(EVENTO_VILLANO_ATURDIDO);
                arma.desactivar();
            }
        }
    }
}

void Nivel::revisarVillano()
{
    if (villano && villano->estaActiva() && jugador.colisionaCon(villano)) {
        motivoDerrota = CAPTURADO;
        estado = PERDIDO;
    }
}

// Una cámara lo vio: se resta tiempo y el villano corre más por unos segundos.
void Nivel::activarAlarma()
{
    tiempoRestante -= PENALIZACION_ALARMA;
    tiempoAlarmaVillano = DURACION_ALARMA;
    enfriamientoAlarma = DURACION_ALARMA;
    registrarEvento(EVENTO_ALARMA);

    if (tiempoRestante <= 0.0) {
        tiempoRestante = 0.0;
        motivoDerrota = TIEMPO_AGOTADO;
        estado = PERDIDO;
    }
}

void Nivel::setVillano(Entidades *nuevoVillano) { villano = nuevoVillano; }

double Nivel::getMultiplicadorVelocidadVillano() const
{
    double factor = 1.0;
    if (tiempoAturdimientoVillano > 0.0)
        factor *= FACTOR_VELOCIDAD_ATURDIDO;
    if (tiempoAlarmaVillano > 0.0)
        factor *= FACTOR_VELOCIDAD_ALARMA;
    return factor;
}

bool Nivel::villanoAturdido() const { return tiempoAturdimientoVillano > 0.0; }
bool Nivel::alarmaActiva() const { return tiempoAlarmaVillano > 0.0; }
bool Nivel::jugadorInvulnerable() const { return invulnerabilidad > 0.0; }
