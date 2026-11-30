#include "ObjetosArmas.h"
#include "PersonajePrincipal.h"

#include <cmath>

namespace {
// Límites del área jugable (la escena mide 1280 x 720).
constexpr double LIMITE_IZQUIERDO = -200.0;
constexpr double LIMITE_DERECHO = 1600.0;
constexpr double LIMITE_INFERIOR = 900.0;
constexpr double PI = 3.14159265358979323846;
}

ObjetosArmas::ObjetosArmas()
    : Entidades(0.0, 0.0, 0.0, 0.0), tipo(HUECO), efectoAplicado(false),
    x0(0.0), y0(0.0), vx0(0.0), vy0(0.0), tiempoVida(0.0), tiempoTranscurrido(0.0),
    carrilObjetivo(-1), resultadoPendiente(false),xPivote(0.0), yPivote(0.0), longitud(0.0), angulo(0.0),
    alcance(0.0), enfriamiento(0.0)
{
    activa = false;
}

void ObjetosArmas::crearHueco(double x, double y, double ancho, double alto)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    vx = vy = 0.0;
    tipo = HUECO;
    efectoAplicado = false;
    carrilObjetivo = -1;
    resultadoPendiente = false;
    activa = true;
}

void ObjetosArmas::crearBotella(double x, double y, double ancho, double alto,
                                double velocidadInicial, double angulo,
                                double tiempoVida, int carrilObjetivo)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    tipo = BOTELLA;
    efectoAplicado = false;

    x0 = x;
    y0 = y;
    vx0 = velocidadInicial * std::cos(angulo);
    vy0 = velocidadInicial * std::sin(angulo);
    vx = vx0;
    vy = vy0;
    this->tiempoVida = tiempoVida;
    tiempoTranscurrido = 0.0;
    this->carrilObjetivo = carrilObjetivo;
    resultadoPendiente = true;
    activa = true;
}




//----------------Nivel 2------------------
void ObjetosArmas::crearBala(double x, double y, double ancho, double alto, double velX, double velY)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    vx = velX;
    vy = velY;
    tipo = BALA;
    efectoAplicado = false;
    carrilObjetivo = -1;
    resultadoPendiente = false;
    activa = true;
}

void ObjetosArmas::crearDinamita(double x, double y, double ancho, double alto,
                                 double velocidadInicial, double angulo,
                                 double tiempoVida, int carrilObjetivo)
{
    // Es una botella con otro efecto: se reutiliza la misma trayectoria.
    crearBotella(x, y, ancho, alto, velocidadInicial, angulo, tiempoVida, carrilObjetivo);
    tipo = DINAMITA;
}

void ObjetosArmas::crearCuchilla(double xPivote, double yPivote, double longitud,
                                 double ancho, double alto, double fase)
{
    tipo = CUCHILLA;
    this->xPivote = xPivote;
    this->yPivote = yPivote;
    this->longitud = longitud;
    this->ancho = ancho;
    this->alto = alto;
    vx = vy = 0.0;
    efectoAplicado = false;
    carrilObjetivo = -1;
    resultadoPendiente = false;
    tiempoTranscurrido = fase;
    enfriamiento = 0.0;

    // Posición inicial según la fase: theta(t) = A cos(w t).
    const double w0 = std::sqrt(GRAVEDAD_CUCHILLA / longitud);
    angulo = ANGULO_MAXIMO * std::cos(w0 * fase);
    x = xPivote + longitud * std::sin(angulo) - ancho / 2.0;
    y = yPivote + longitud * std::cos(angulo) - alto / 2.0;
    activa = true;
}

void ObjetosArmas::crearCamara(double xPivote, double yPivote, double alcance)
{
    tipo = CAMARA;
    this->xPivote = xPivote;
    this->yPivote = yPivote;
    this->alcance = alcance;
    ancho = 24.0;
    alto = 24.0;
    x = xPivote - ancho / 2.0;
    y = yPivote - alto / 2.0;
    vx = vy = 0.0;
    efectoAplicado = false;
    carrilObjetivo = -1;
    resultadoPendiente = false;
    tiempoTranscurrido = 0.0;
    angulo = 0.0;
    activa = true;
}

//____________________________________________



void ObjetosArmas::liberar()
{
    activa = false;
    resultadoPendiente = false;
}


//____________AQUI SE MODIFICO________________
void ObjetosArmas::actualizar(double dt)
{
    if (!activa || dt <= 0.0)
        return;

    if (tipo == HUECO) {
        mover(dt);
        return;
    }

    if (tipo ==BALA){
        mover(dt);
        // En el nivel 1 la bala cruza la pantalla: si se sale se libera la casilla.
        if (x > LIMITE_DERECHO || x < LIMITE_IZQUIERDO)
            desactivar();
        return;
    }

    tiempoTranscurrido += dt;




    //__________________parte agregada para nivel 2___________
    if (tipo == CUCHILLA) {
        if (enfriamiento > 0.0)
            enfriamiento -= dt;
        const double w = std::sqrt(GRAVEDAD_CUCHILLA / longitud);
        angulo = ANGULO_MAXIMO * std::cos(w * tiempoTranscurrido);
        x = xPivote + longitud * std::sin(angulo) - ancho / 2.0;
        y = yPivote + longitud * std::cos(angulo) - alto / 2.0;
        return;
    }

    if (tipo == CAMARA) {
        angulo = std::fmod(VELOCIDAD_GIRO * tiempoTranscurrido, 2.0 * PI);
        return;
    }

    //____________________________________________________________



    // Movimiento parabólico: x = x0 + vx0*t ; y = y0 + vy0*t + g*t^2/2.
    x = x0 + vx0 * tiempoTranscurrido;
    y = y0 + vy0 * tiempoTranscurrido
        + 0.5 * GRAVEDAD * tiempoTranscurrido * tiempoTranscurrido;

    // Velocidad instantánea (útil para orientar el sprite): vy = vy0 + g*t.
    vx = vx0;
    vy = vy0 + GRAVEDAD * tiempoTranscurrido;

    if (tiempoTranscurrido >= tiempoVida
        || x < LIMITE_IZQUIERDO || x > LIMITE_DERECHO || y > LIMITE_INFERIOR)
        desactivar();
}

// El hueco y la botella quitan una vida; el nivel solo termina si el personaje se queda sin vidas.
void ObjetosArmas::colocarefect(PersonajePrincipal *jugador)
{
    if (!jugador || efectoAplicado || !activa)
        return;

    // La dinamita no quita vidas: el Nivel le suma tiempo al reloj.
    if (tipo == DINAMITA) {
        efectoAplicado = true;
        desactivar();
        return;
    }

    jugador->recibirDanio();
    efectoAplicado = true;
    desactivar();
}

bool ObjetosArmas::detecta(const Entidades *objetivo) const
{
    if (!activa || tipo != CAMARA || !objetivo)
        return false;

    const double dx = objetivo->getCentroX() - xPivote;
    const double dy = objetivo->getCentroY() - yPivote;
    if (std::sqrt(dx * dx + dy * dy) > alcance)
        return false;

    double diferencia = std::atan2(dy, dx) - angulo;
    while (diferencia > PI) diferencia -= 2.0 * PI;
    while (diferencia < -PI) diferencia += 2.0 * PI;

    return std::abs(diferencia) <= CAMPO_VISION / 2.0;
}

void ObjetosArmas::calcularLanzamiento(double xInicial, double yInicial,
                                       double xObjetivo, double yObjetivo,
                                       double tiempoVuelo,
                                       double &velocidadInicial, double &angulo)
{
    if (tiempoVuelo <= 0.0) {
        velocidadInicial = 0.0;
        angulo = 0.0;
        return;
    }

    const double vxInicial = (xObjetivo - xInicial) / tiempoVuelo;
    const double vyInicial = (yObjetivo - yInicial
                              - 0.5 * GRAVEDAD * tiempoVuelo * tiempoVuelo)
                             / tiempoVuelo;

    velocidadInicial = std::hypot(vxInicial, vyInicial);
    angulo = std::atan2(vyInicial, vxInicial);
}

TipoArma ObjetosArmas::getTipo() const { return tipo; }
bool ObjetosArmas::esBotella() const { return tipo == BOTELLA; }
bool ObjetosArmas::esProyectil() const { return tipo == BOTELLA || tipo == DINAMITA; }
bool ObjetosArmas::viajaConCarretera() const { return tipo == HUECO; }
bool ObjetosArmas::efectoFueAplicado() const { return efectoAplicado; }
bool ObjetosArmas::huboImpacto() const { return efectoAplicado; }
int ObjetosArmas::getCarrilObjetivo() const { return carrilObjetivo; }
bool ObjetosArmas::resultadoPorRegistrar() const { return resultadoPendiente; }
void ObjetosArmas::resultadoRegistrado() { resultadoPendiente = false; }
double ObjetosArmas::getAngulo() const { return angulo; }
double ObjetosArmas::getAlcance() const { return alcance; }
double ObjetosArmas::getXPivote() const { return xPivote; }
double ObjetosArmas::getYPivote() const { return yPivote; }
