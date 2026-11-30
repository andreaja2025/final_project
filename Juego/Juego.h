#ifndef JUEGO_H
#define JUEGO_H

#include "Nivel.h"

// Propietario del nivel activo (relación 1 a 0..1 con Nivel).
class Juego
{
private:
    Nivel *nivel;          // solo existe el nivel que se está jugando
    bool iniciado;
    bool modoDificil;      // se elige en la pantalla de dificultad (solo afecta al nivel 1)

public:
    Juego();
    ~Juego();

    Juego(const Juego&) = delete;
    Juego& operator=(const Juego&) = delete;

    void iniciar();                           // empieza el nivel 1 (destruye el nivel anterior)
    void setModoDificil(bool dificil);
    bool esModoDificil() const;
    void actualizar(double dt);
    void manejarEntrada(int tecla);
    void manejarMovimiento(int dx, int dy);   // nivel 2: dirección presionada (-1, 0, 1)
    void iniciarNivel2();                     // para pasar del nivel 1 al 2
    void reiniciarNivelActual();              // vuelve a cargar el nivel en el que se está
    Nivel& getNivel();
    const Nivel& getNivel() const;
    bool estaIniciado() const;
};

#endif // JUEGO_H
