#include "Guardia.h"

Guardia::Guardia()
    : Entidades(0.0, 0.0, 0.0, 0.0), vida(1), limiteInicio(0.0), limiteFin(0.0),
    horizontal(true), velocidadPatrulla(80)
{
    activa = false;
}

Guardia::Guardia(double x, double y, double ancho, double alto,
                 double limiteInicio, double limiteFin, bool horizontal)
    : Entidades(x,y,ancho,alto), vida(1), limiteInicio(limiteInicio), limiteFin(limiteFin),
    horizontal(horizontal), velocidadPatrulla(80)
{
    if (horizontal == true){
        setVelocidad(velocidadPatrulla, 0);
    }
    else{
        setVelocidad(0, velocidadPatrulla);
    }
}

void Guardia::crear(double x, double y, double ancho, double alto,
                    double limiteInicio, double limiteFin, bool horizontal)
{
    this->x = x;
    this->y = y;
    this->ancho = ancho;
    this->alto = alto;
    this->limiteInicio = limiteInicio;
    this->limiteFin = limiteFin;
    this->horizontal = horizontal;
    vida = 1;
    activa = true;

    if (horizontal == true)
        setVelocidad(velocidadPatrulla, 0);
    else
        setVelocidad(0, velocidadPatrulla);
}

void Guardia::actualizar(double dt)
{
    mover(dt);

    if (horizontal == true){ //caso extremo derecho
        if (x >= limiteFin){
            x = limiteFin;
            vx = -velocidadPatrulla; //hacemos que se mueva para abajo a su inicio
        }

        else if (x <= limiteInicio){
            x = limiteInicio;
            vx = velocidadPatrulla;
        }
    }

    else{
        if(y >= limiteFin){
            y = limiteFin;
            vy = -velocidadPatrulla;
        }

        else if (y <= limiteInicio){
            y = limiteInicio;
            vy = velocidadPatrulla;
        }
    }

}

void Guardia::recibirDisparo()
{
    vida--;
    if (vida <= 0){
        vida = 0;
        desactivar();
    }
}

bool Guardia::estaVivo() const{
    return vida > 0;
}