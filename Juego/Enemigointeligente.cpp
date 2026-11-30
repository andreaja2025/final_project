#include "Enemigointeligente.h"
#include <cmath>

Enemigointeligente::Enemigointeligente()
    : Entidades(0.0, 0.0, 0.0, 0.0), tamanoCelda(48.0), jugadorX(0.0), jugadorY(0.0),
    alarma(false), veJugador(false), objetivoConocido(false), objetivoF(0), objetivoC(0),
    longitudRuta(0), pasoActual(0), rutaDestinoF(-1), rutaDestinoC(-1),
    velocidad(80.0), factorVelocidad(1.0), tiempoAturdido(0.0)
{
    activa = false;
    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c) {
            visitas[f][c] = 0.0;
            mapa[f][c] = 1;
        }
}

void Enemigointeligente::reiniciar(double x, double y, double ancho, double alto,
                                   const unsigned char mapaNivel[][COLUMNAS], double tamanoCelda)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    vx = vy = 0.0;
    activa = true;

    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c) {
            mapa[f][c] = mapaNivel[f][c];     // copia del laberinto del nivel
            visitas[f][c] = 0.0;              // todavía no sabe nada de Terminator
        }
    this->tamanoCelda = tamanoCelda;
    alarma = false;
    veJugador = false;
    objetivoConocido = false;
    objetivoF = objetivoC = 0;
    longitudRuta = 0;
    pasoActual = 0;
    rutaDestinoF = rutaDestinoC = -1;
    velocidad = 80.0;
    factorVelocidad = 1.0;
    tiempoAturdido = 0.0;
}

// ---------------------------------------------------------------- PERCEPCIÓN
// Terminator se percibe si hay línea de visión libre (sin muros) y está a menos de VISION_CELDAS,
// o si una cámara dio la alarma (entonces su posición es conocida sin importar la distancia).
void Enemigointeligente::percibir(double jugX, double jugY, bool alarma)
{
    jugadorX = jugX;
    jugadorY = jugY;
    this->alarma = alarma;

    const double dx = jugX - getCentroX();
    const double dy = jugY - getCentroY();
    const bool cerca = std::sqrt(dx * dx + dy * dy) <= VISION_CELDAS * tamanoCelda;
    veJugador = cerca && lineaLibre(getCentroX(), getCentroY(), jugX, jugY);

    if (veJugador || alarma) {
        const int f = int(jugY / tamanoCelda);
        const int c = int(jugX / tamanoCelda);
        if (f >= 0 && f < FILAS && c >= 0 && c < COLUMNAS && mapa[f][c] == 0) {
            objetivoConocido = true;
            objetivoF = f;
            objetivoC = c;
        }
    }
}

// Recorre el segmento cada 6 px: si toca un muro no hay línea de visión.
bool Enemigointeligente::lineaLibre(double x0, double y0, double x1, double y1) const
{
    const double dx = x1 - x0, dy = y1 - y0;
    const double largo = std::sqrt(dx * dx + dy * dy);
    const int pasos = int(largo / 6.0) + 1;
    for (int i = 0; i <= pasos; ++i) {
        const double t = double(i) / pasos;
        const int f = int((y0 + dy * t) / tamanoCelda);
        const int c = int((x0 + dx * t) / tamanoCelda);
        if (f < 0 || f >= FILAS || c < 0 || c >= COLUMNAS || mapa[f][c] != 0)
            return false;
    }
    return true;
}

// ---------------------------------------------------------------- APRENDIZAJE
// Se llama cada cierto tiempo: lo viejo se atenúa y la celda actual de Terminator suma una visita.
void Enemigointeligente::aprender()
{
    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c)
            visitas[f][c] *= OLVIDO;

    const int f = int(jugadorY / tamanoCelda);
    const int c = int(jugadorX / tamanoCelda);
    if (f >= 0 && f < FILAS && c >= 0 && c < COLUMNAS)
        visitas[f][c] += 1.0;
}

// ---------------------------------------------------------------- ACCIÓN (aturdimiento)
void Enemigointeligente::aturdir(double duracion)
{
    tiempoAturdido = duracion;
    vx = vy = 0.0;
}

void Enemigointeligente::setFactorVelocidad(double factor)
{
    factorVelocidad = factor > 0.0 ? factor : 1.0;
}

// Cambia una celda del mapa que conoce (la puerta pasa de muro a pasillo al abrirse).
void Enemigointeligente::setCelda(int fila, int columna, unsigned char valor)
{
    if (fila < 0 || fila >= FILAS || columna < 0 || columna >= COLUMNAS)
        return;
    mapa[fila][columna] = valor;
    rutaDestinoF = rutaDestinoC = -1;             // fuerza a razonar de nuevo con el mapa nuevo
    longitudRuta = pasoActual = 0;
}

// ---------------------------------------------------------------- RAZONAMIENTO
// Dijkstra sobre la cuadrícula. Entrar a una celda cuesta 1, y menos mientras más veces haya pasado
// Terminator por ahí (mínimo 0.2): así prefiere las rutas que el jugador suele usar.
void Enemigointeligente::dijkstra(int origenF, int origenC, int destinoF, int destinoC)
{
    const int n = FILAS * COLUMNAS;
    const double INF = 1.0e9;
    const int posOrigen = origenF * COLUMNAS + origenC;
    const int posDestino = destinoF * COLUMNAS + destinoC;

    for (int i = 0; i < n; ++i) {
        dist[i] = INF;
        previo[i] = -1;
        visitado[i] = false;
    }
    dist[posOrigen] = 0.0;

    static const int moverF[4] = {-1, 1, 0, 0};
    static const int moverC[4] = {0, 0, -1, 1};

    for (int paso = 0; paso < n; ++paso) {
        int u = -1;
        for (int i = 0; i < n; ++i)
            if (!visitado[i] && dist[i] < INF && (u == -1 || dist[i] < dist[u]))
                u = i;
        if (u == -1 || u == posDestino)
            break;
        visitado[u] = true;

        const int f = u / COLUMNAS, c = u % COLUMNAS;
        for (int j = 0; j < 4; ++j) {
            const int nf = f + moverF[j], nc = c + moverC[j];
            if (nf < 0 || nf >= FILAS || nc < 0 || nc >= COLUMNAS || mapa[nf][nc] != 0)
                continue;

            double costo = 1.0 - 0.1 * visitas[nf][nc];
            if (costo < 0.2)
                costo = 0.2;

            const int v = nf * COLUMNAS + nc;
            if (dist[u] + costo < dist[v]) {
                dist[v] = dist[u] + costo;
                previo[v] = u;
            }
        }
    }

    longitudRuta = 0;
    pasoActual = 0;
    rutaDestinoF = destinoF;
    rutaDestinoC = destinoC;
    if (dist[posDestino] >= INF)
        return;                                   // no hay camino

    // Se arma de atrás hacia adelante y se guarda en orden origen -> destino.
    int cantidad = 0;
    for (int actual = posDestino; actual != -1; actual = previo[actual])
        ++cantidad;
    int i = cantidad - 1;
    for (int actual = posDestino; actual != -1; actual = previo[actual], --i) {
        rutaF[i] = actual / COLUMNAS;
        rutaC[i] = actual % COLUMNAS;
    }
    longitudRuta = cantidad;
    pasoActual = 1;                               // la celda 0 es donde ya está
}

// Si sabe dónde está Terminator va hacia allá; si no, patrulla hacia la celda más usada por él.
bool Enemigointeligente::elegirDestino(int &destinoF, int &destinoC) const
{
    if (objetivoConocido) {
        destinoF = objetivoF;
        destinoC = objetivoC;
        return true;
    }
    double mejor = 0.5;                            // por debajo de esto aún no aprendió nada útil
    bool hay = false;
    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c)
            if (mapa[f][c] == 0 && visitas[f][c] > mejor) {
                mejor = visitas[f][c];
                destinoF = f;
                destinoC = c;
                hay = true;
            }
    return hay;
}

void Enemigointeligente::actualizar(double dt)
{
    if (!activa || dt <= 0.0)
        return;

    // Aturdido: se queda quieto y después retoma lo que estaba haciendo.
    if (tiempoAturdido > 0.0) {
        tiempoAturdido -= dt;
        vx = vy = 0.0;
        return;
    }

    const int origenF = int(getCentroY() / tamanoCelda);
    const int origenC = int(getCentroX() / tamanoCelda);
    if (origenF < 0 || origenF >= FILAS || origenC < 0 || origenC >= COLUMNAS)
        return;

    int destinoF = -1, destinoC = -1;
    if (!elegirDestino(destinoF, destinoC)) {
        vx = vy = 0.0;
        return;
    }

    // Llegó al último lugar donde lo vio y ya no lo ve: olvida el objetivo y vuelve a patrullar.
    if (objetivoConocido && !veJugador && !alarma
        && origenF == objetivoF && origenC == objetivoC) {
        objetivoConocido = false;
        if (!elegirDestino(destinoF, destinoC)) {
            vx = vy = 0.0;
            return;
        }
    }

    // La ruta solo se recalcula si cambió el destino o no hay ruta (no en cada fotograma).
    if (destinoF != rutaDestinoF || destinoC != rutaDestinoC || pasoActual >= longitudRuta)
        if (!(origenF == destinoF && origenC == destinoC))
            dijkstra(origenF, origenC, destinoF, destinoC);

    const double rapidez = velocidad * factorVelocidad;
    double restante = rapidez * dt;
    vx = vy = 0.0;

    // En la misma celda que Terminator (y viéndolo) va directo hacia él, sin esperar al centro.
    if (veJugador && origenF == int(jugadorY / tamanoCelda) && origenC == int(jugadorX / tamanoCelda)) {
        const double dx = jugadorX - getCentroX(), dy = jugadorY - getCentroY();
        const double d = std::sqrt(dx * dx + dy * dy);
        if (d > 1e-6) {
            const double paso = std::fmin(d, restante);
            x += dx / d * paso;
            y += dy / d * paso;
            setVelocidad(dx / d * rapidez, dy / d * rapidez);
        }
        return;
    }

    // Sigue la ruta: de centro de celda en centro de celda, sin perder lo que sobra del paso.
    while (restante > 1e-9 && pasoActual < longitudRuta) {
        const double objetivoX = rutaC[pasoActual] * tamanoCelda + tamanoCelda / 2.0 - ancho / 2.0;
        const double objetivoY = rutaF[pasoActual] * tamanoCelda + tamanoCelda / 2.0 - alto / 2.0;
        const double dx = objetivoX - x, dy = objetivoY - y;
        const double d = std::sqrt(dx * dx + dy * dy);

        if (d <= restante) {
            x = objetivoX;
            y = objetivoY;
            restante -= d;
            ++pasoActual;
            if (d > 1e-9)
                setVelocidad(dx / d * rapidez, dy / d * rapidez);
        } else {
            x += dx / d * restante;
            y += dy / d * restante;
            setVelocidad(dx / d * rapidez, dy / d * rapidez);
            restante = 0.0;
        }
    }
}

bool Enemigointeligente::estaAturdido() const { return tiempoAturdido > 0.0; }
bool Enemigointeligente::veAlJugador() const { return veJugador; }
int Enemigointeligente::getLongitudRuta() const { return longitudRuta; }
double Enemigointeligente::getVisitas(int fila, int columna) const
{
    if (fila < 0 || fila >= FILAS || columna < 0 || columna >= COLUMNAS)
        return 0.0;
    return visitas[fila][columna];
}