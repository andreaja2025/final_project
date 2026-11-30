#ifndef ENEMIGOINTELIGENTE_H
#define ENEMIGOINTELIGENTE_H

#include "Entidades.h"

// Aureliano-Skynet: agente autónomo del nivel 2 (percibe, razona, actúa y aprende).
//
//   Percepción:   conoce el laberinto (muros y pasillos) y la posición de Terminator cuando lo ve
//                 (hay línea de visión libre y está cerca) o cuando la alarma de una cámara lo delata.
//   Razonamiento: Dijkstra desde su celda hasta el objetivo. El costo de entrar a una celda baja si
//                 Terminator ya pasó por ella: prefiere las rutas que el jugador ha usado.
//   Acción:       sigue la ruta celda por celda. Una bala lo aturde (se queda quieto) y luego retoma.
//   Aprendizaje:  anota por dónde pasa Terminator (con olvido gradual) y actualiza sus preferencias.
//                 Cuando no lo ve, patrulla hacia la zona donde más lo ha visto.
class Enemigointeligente : public Entidades
{
public:
    static constexpr int FILAS = 13;
    static constexpr int COLUMNAS = 25;
    static constexpr double VISION_CELDAS = 7.0;     // a cuántas celdas "ve" a Terminator
    static constexpr double OLVIDO = 0.985;          // cuánto se atenúa lo aprendido en cada observación

private:
    // El laberinto: 1 = pared, 0 = pasillo.
    unsigned char mapa[FILAS][COLUMNAS];
    double tamanoCelda;

    // percepción
    double jugadorX, jugadorY;
    bool alarma;
    bool veJugador;              // línea de visión libre en este ciclo
    bool objetivoConocido;       // sabe (o recuerda) dónde está Terminator
    int objetivoF, objetivoC;    // última celda en la que lo percibió

    // aprendizaje: cuánto ha usado Terminator cada celda (pesa más lo reciente)
    double visitas[FILAS][COLUMNAS];

    // razonamiento (Dijkstra). Los arreglos de trabajo son miembros: no se piden en cada cálculo.
    int rutaF[FILAS * COLUMNAS];
    int rutaC[FILAS * COLUMNAS];
    int longitudRuta;
    int pasoActual;
    int rutaDestinoF, rutaDestinoC;   // destino para el que se calculó la ruta actual
    double dist[FILAS * COLUMNAS];
    int previo[FILAS * COLUMNAS];
    bool visitado[FILAS * COLUMNAS];

    // acción
    double velocidad;
    double factorVelocidad;      // la alarma de una cámara lo acelera (lo fija el Nivel)
    double tiempoAturdido;

    void dijkstra(int origenF, int origenC, int destinoF, int destinoC);
    bool lineaLibre(double x0, double y0, double x1, double y1) const;
    bool elegirDestino(int &destinoF, int &destinoC) const;

public:
    Enemigointeligente();

    void reiniciar(double x, double y, double ancho, double alto,
                   const unsigned char mapaNivel[][COLUMNAS], double tamanoCelda);

    void percibir(double jugX, double jugY, bool alarma);
    void aprender();
    void aturdir(double duracion);
    void setFactorVelocidad(double factor);
    void setCelda(int fila, int columna, unsigned char valor);   // p. ej. cuando se abre la puerta
    void actualizar(double dt) override;

    bool estaAturdido() const;
    bool veAlJugador() const;
    int getLongitudRuta() const;
    double getVisitas(int fila, int columna) const;
};

#endif // ENEMIGOINTELIGENTE_H
