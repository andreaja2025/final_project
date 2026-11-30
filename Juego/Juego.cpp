#include "Juego.h"

Juego::Juego() : nivel(new Nivel()), iniciado(false), modoDificil(false) {}

Juego::~Juego()
{
    delete nivel;
}

// Memoria: Juego solo guarda el nivel que se está jugando. Al empezar el nivel 1 se destruye lo que
// hubiera (por ejemplo un nivel 2 terminado) y se crea un Nivel nuevo, así mientras el nivel 1 está
// activo no existe ningún dato del nivel 2 (mapa, guardias, agente, trampas).
void Juego::iniciar()
{
    delete nivel;
    nivel = new Nivel();
    nivel->setModoDificil(modoDificil);
    nivel->cargar();
    iniciado = true;
}

void Juego::setModoDificil(bool dificil) { modoDificil = dificil; }
bool Juego::esModoDificil() const { return modoDificil; }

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

// Pasa al nivel 2: el nivel 1 se destruye (ya no hace falta) y se crea el nivel 2 limpio.
void Juego::iniciarNivel2()
{
    delete nivel;
    nivel = new Nivel();
    nivel->cargarNivel2();
    iniciado = true;
}

void Juego::reiniciarNivelActual()
{
    if (nivel->getNumeroNivel() == 2)
        nivel->cargarNivel2();
    else
        iniciar();
    iniciado = true;
}

Nivel& Juego::getNivel() { return *nivel; }
const Nivel& Juego::getNivel() const { return *nivel; }
bool Juego::estaIniciado() const { return iniciado; }
