#ifndef ENEMIGOINTELIGENTE_H
#define ENEMIGOINTELIGENTE_H

#include "Entidades.h"


class Enemigointeligente : public Entidades
{
public:
    static constexpr int FILAS = 13;
    static constexpr int COLUMNAS = 25;

private:
    // El laberinto: 1 = pared, 0 = pasillo.
    int mapa[FILAS][COLUMNAS];
    double tamanoCelda; //cuanto mide cada celda


    //percepcion
    double jugadorX, jugadorY;
    bool alarma;


    //razonamiento (Dijkstra)
    int rutaF[FILAS * COLUMNAS]; //esta junto con rutac tienen la informacion de la posicion destino
    int rutaC[FILAS * COLUMNAS];
    int longitudRuta;
    int pasoActual;

    //Accion moverse
    double velocidad;
    double tiempoAturdido;

    //Aprendizaje, vamos a ver cuanto tiempo esta el jugador en cada celda
    int visitas[FILAS][COLUMNAS];

    void dijkstra(int origenF, int origenC, int destinoF, int destinoC);

public:
    Enemigointeligente();

    void reiniciar(double x, double y, double ancho, double alto,
                   const unsigned char mapaNivel[][COLUMNAS], double tamanoCelda);

    void percibir(double jugX, double jugY, bool alarma);
    void aprender();
    void aturdir(double duracion);
    void actualizar(double dt) override;
};

#endif // ENEMIGOINTELIGENTE_H
