#ifndef OBJETOSESTATICOS_H
#define OBJETOSESTATICOS_H

#include "Entidades.h"

class PersonajePrincipal;

enum TipoObjetoEstatico {
    CAJA,
    CONO,
    LLANTA,
    PREMIO,   // el premio "rapidín" también es un objeto que viaja con la carretera
    CODIGO,     //código de la puerta
    HOJA,      //libro de Gabo (Compuesto de N paginas)
    PISTOLA,    //3 balas (también aparece en el nivel 1 en modo difícil)
    PUERTA,     // se abre si el personaje tiene el código y el libro
    GABO        // el escritor atado a una silla: al tocarlo (con la puerta abierta) se gana el nivel 2
};

// Objetos que van apareciendo en la carretera y viajan con ella (vx, vy los fija el nivel
// con la velocidad de scroll):
//   - CAJA, CONO, LLANTA: obstáculos. El choque con cualquiera de ellos termina el nivel.
//   - PREMIO: al recogerlo tiene un efecto sobre el personaje ("rapidín").
// El Nivel guarda un arreglo fijo de estos objetos y reutiliza las casillas inactivas.
class ObjetosEstaticos : public Entidades
{
private:
    TipoObjetoEstatico tipo;
    int carril;                  // Carril del obstáculo (-1 para el premio).

    // Datos del premio (solo se usan cuando tipo == PREMIO).
    bool premioRapidin;
    double duracionEfect;
    bool recogido;

    void aplicarPremio(PersonajePrincipal *jugador);
    void aplicarChoque(PersonajePrincipal *jugador);

public:
    static constexpr double RESTITUCION = 0.65;
    static constexpr double DURACION_IMPACTO = 1.2;   // Segundos de retroceso antes de perder.
    static constexpr double DURACION_RAPIDIN = 4.5;   // Segundos que dura el premio.
    static constexpr unsigned short MUNICION_PISTOLA = 3;
    static constexpr unsigned short HOJAS_NECESARIAS = 3; //3 hojas necesarias

    ObjetosEstaticos();          // Casilla libre (inactiva).

    // Reciclan la casilla: le dan valores nuevos y la activan.
    void crearObstaculo(double x, double y, double ancho, double alto,
                        TipoObjetoEstatico tipo, int carril);
    void crearPremio(double x, double y, double ancho, double alto,
                     bool premioRapidin = true, double duracionEfect = DURACION_RAPIDIN);

    //_____________NIVEL 2_______________
    void crearPistola(double x, double y, double ancho, double alto);
    void crearCodigo(double x, double y, double ancho, double alto);
    void crearHoja(double x, double y, double ancho, double alto);
    void crearPuerta(double x, double y, double ancho, double alto);
    void crearGabo(double x, double y, double ancho, double alto);


    void actualizar(double dt) override;
    void colocarefect(PersonajePrincipal *jugador);

    TipoObjetoEstatico getTipo() const;
    int getCarril() const;
    bool esPremio() const;
    bool esObstaculo() const;    // CAJA, CONO o LLANTA (choque fatal)
    bool esRecogible() const;    // PREMIO o PISTOLA (se recogen al tocarlos)
    bool fueRecogido() const;
};

#endif // OBJETOSESTATICOS_H