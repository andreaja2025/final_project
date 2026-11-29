#include "Enemigointeligente.h"
#include <cmath>

Enemigointeligente::Enemigointeligente()
    : Entidades(0.0, 0.0, 0.0, 0.0),tamanoCelda(48.0),jugadorX(0.0), jugadorY(0.0),alarma(false),longitudRuta(0), pasoActual(0),velocidad(110.0),
    tiempoAturdido(0.0)
{
    activa = false;
    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c) {
            visitas[f][c] = 0;                 //nadie ha pasado por ninguna celda todavía
            mapa[f][c] = 1;                    //todo es una pared
        }
}

void Enemigointeligente::reiniciar(double x, double y, double ancho, double alto, const unsigned char mapaNivel[][COLUMNAS], double tamanoCelda)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    vx = vy = 0.0;
    activa = true;

    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c)
            mapa[f][c] = mapaNivel[f][c];   //Aqui se copia el laberinto del nivel2
    this->tamanoCelda = tamanoCelda;
    alarma = false;
    longitudRuta = 0;
    pasoActual = 0;
    velocidad = 110.0;                 //Velocidad inicial
    tiempoAturdido = 0.0;              //No empieza aturdido

    for (int f = 0; f < FILAS; ++f)
        for (int c = 0; c < COLUMNAS; ++c)
            visitas[f][c] = 0;         //Todavia no conocemos los movimientos del jugador
}

//PERCEPCION
void Enemigointeligente::percibir(double jugX, double jugY, bool alarma)
{
    jugadorX = jugX;                   //Estas variables guardan donde esta el jugador en pixeles
    jugadorY = jugY;
    this->alarma = alarma;
}

//ACCION
void Enemigointeligente::aturdir(double duracion)
{
    tiempoAturdido = 3; //queda aturdido 3 segundos
}

//APRENDIZAJE
void Enemigointeligente::aprender()
{
    const int f = int(jugadorY / tamanoCelda);   // convertimos la posicion en pixeles del jugador en numero de fila y columna
    const int c = int(jugadorX / tamanoCelda);
    if (f >= 0 && f < FILAS && c >= 0 && c < COLUMNAS)
        visitas[f][c]++;                          //sumamos la visita del jugador a cada celda
}

//RAZONAMIENTO Dijkstra
void Enemigointeligente::dijkstra(int origenF, int origenC, int destinoF, int destinoC) {
    const int n = FILAS * COLUMNAS;
    const double INF = 1000000000;

    int posOrigen = origenF * COLUMNAS + origenC;
    int posDestino = destinoF * COLUMNAS + destinoC;

    double dist[n];
    int previo[n];
    bool visitado[n];
    for (int i = 0; i < n; i++) {
        dist[i] = INF;
        previo[i] = -1;
        visitado[i] = false;
    }
    dist[posOrigen] = 0;

    //arriba, abajo, izquierda, derecha
    int moverF[4] = {-1, 1, 0, 0};
    int moverC[4] = {0, 0, -1, 1};

    for (int paso = 0; paso < n; paso++)
    {
        //buscamos la celda sin visitar con menor distancia
        int u = -1;
        for (int i = 0; i < n; i++) {
            if (!visitado[i] && dist[i] != INF) {
                if (u == -1 || dist[i] < dist[u]) {
                    u = i;
                }
            }
        }
        if (u == -1) {
            break;
        }
        visitado[u] = true;

        int f = u / COLUMNAS;
        int c = u % COLUMNAS;

        //revisamos las 4 celdas de al lado
        for (int j = 0; j < 4; j++) {
            int nf = f + moverF[j];
            int nc = c + moverC[j];

            if (nf < 0 || nf >= FILAS || nc < 0 || nc >= COLUMNAS) {
                continue;
            }
            if (mapa[nf][nc] == 1) {
                continue;
            }

            //costo de entrar a esa celda, baja si el jugador pasa mucho por ahí
            double costo = 1.0 - 0.1 * visitas[nf][nc];
            if (costo < 0.2) {
                costo = 0.2;
            }

            int v = nf * COLUMNAS + nc;
            if (dist[u] + costo < dist[v]) {
                dist[v] = dist[u] + costo;
                previo[v] = u;
            }
        }
    }

    longitudRuta = 0;
    pasoActual = 0;

    //si no se pudo llegar al destino no hay ruta
    if (dist[posDestino] == INF) {
        return;
    }

    //recorremos el camino desde el destino hacia atras
    int temporal[n];
    int cantidad = 0;
    int actual = posDestino;
    while (actual != -1) {
        temporal[cantidad] = actual;
        cantidad++;
        actual = previo[actual];
    }

    //lo guardamos en rutaF y rutaC en orden: del origen al destino
    for (int i = 0; i < cantidad; i++) {
        int celda = temporal[cantidad - 1 - i];
        rutaF[i] = celda / COLUMNAS;
        rutaC[i] = celda % COLUMNAS;
    }

    longitudRuta = cantidad;
    pasoActual = 1;
}


void Enemigointeligente::actualizar(double dt)
{
    if (!activa || dt <= 0.0) {
        return;
    }

    //si esta aturdido se queda quieto
    if (tiempoAturdido > 0.0) {
        tiempoAturdido -= dt;
        vx = 0;
        vy = 0;
        return;
    }

    //celda donde esta ahora
    int origenF = int(getCentroY() / tamanoCelda);
    int origenC = int(getCentroX() / tamanoCelda);
    if (origenF < 0 || origenF >= FILAS || origenC < 0 || origenC >= COLUMNAS) {
        return;
    }

    //elegimos el destino
    int destinoF = -1;
    int destinoC = -1;

    if (alarma == true)
    {
        //con alarma va donde esta el jugador
        destinoF = int(jugadorY / tamanoCelda);
        destinoC = int(jugadorX / tamanoCelda);
    }
    else
    {
        //sin alarma va a la celda donde mas ha visto al jugador
        int mejor = 0;
        for (int f = 0; f < FILAS; f++) {
            for (int c = 0; c < COLUMNAS; c++) {
                if (visitas[f][c] > mejor) {
                    mejor = visitas[f][c];
                    destinoF = f;
                    destinoC = c;
                }
            }
        }
    }

    //si no hay destino o es una pared se queda quieto
    if (destinoF < 0 || destinoF >= FILAS || destinoC < 0 || destinoC >= COLUMNAS) {
        vx = 0;
        vy = 0;
        return;
    }
    if (mapa[destinoF][destinoC] == 1) {
        vx = 0;
        vy = 0;
        return;
    }


    dijkstra(origenF, origenC, destinoF, destinoC);

    //si ya llega se queda quieto
    if (pasoActual >= longitudRuta) {
        vx = 0;
        vy = 0;
        return;
    }

    //con alarma corre mas rapido
    double rapidez = velocidad;
    if (alarma == true) {
        rapidez = velocidad * 1.3;
    }

    //se dirige al centro de la celda siguiente
    double objetivoX = rutaC[pasoActual] * tamanoCelda + tamanoCelda / 2.0 - ancho / 2.0;
    double objetivoY = rutaF[pasoActual] * tamanoCelda + tamanoCelda / 2.0 - alto / 2.0;

    double dx = objetivoX - x;
    double dy = objetivoY - y;
    double distancia = std::sqrt(dx * dx + dy * dy);

    if (distancia <= rapidez * dt)
    {
        x = objetivoX;
        y = objetivoY;
        vx = 0;
        vy = 0;
    }
    else
    {
        //se mueve hacia el objetivo
        setVelocidad(rapidez * dx / distancia, rapidez * dy / distancia);
        mover(dt);
    }
}