#include "Juego.h"

Juego::Juego() : nivel(new Nivel()), iniciado(false) {}

Juego::~Juego()
{
    delete nivel;
}

void Juego::iniciar()
{
    nivel->cargar();
    iniciado = true;
}

void Juego::actualizar(double dt)
{
    if (iniciado)
        nivel->actualizar(dt);
}

void Juego::manejarEntrada(int tecla)
{
    if (iniciado)
        nivel->entradas(tecla);
}

void Juego::manejarMovimiento(int dx, int dy)
{
    if (iniciado)
        nivel->moverJugador(dx, dy);
}

void Juego::iniciarNivel2()
{
    nivel->cargarNivel2();
    iniciado = true;
}

void Juego::reiniciarNivelActual()
{
    if (nivel->getNumeroNivel() == 2)
        nivel->cargarNivel2();
    else
        nivel->cargar();
    iniciado = true;
}

Nivel& Juego::getNivel() { return *nivel; }
const Nivel& Juego::getNivel() const { return *nivel; }
bool Juego::estaIniciado() const { return iniciado; }
