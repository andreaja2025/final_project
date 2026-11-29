#ifndef GUARDIA_H
#define GUARDIA_H

#include "Entidades.h"

class Guardia : public Entidades
{
private:
    int vida;
    double limiteInicio;
    double limiteFin;
    bool horizontal;
    double velocidadPatrulla;

public:
    Guardia();
    Guardia(double x, double y, double ancho, double alto,
            double limiteInicio, double limiteFin, bool horizontal);

    void crear(double x, double y, double ancho, double alto,
               double limiteInicio, double limiteFin, bool horizontal);

    void actualizar(double dt) override;
    void recibirDisparo();
    bool estaVivo() const;
};

#endif // GUARDIA_H
