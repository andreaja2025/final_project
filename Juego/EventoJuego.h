#ifndef EVENTOJUEGO_H
#define EVENTOJUEGO_H

// (actualmente: sonido). Es solo un tipo de dato: no tiene lógica ni depende de Qt.
enum EventoJuego {
    EVENTO_NIVEL_INICIADO,       // el nivel se cargó (también al reiniciar)
    EVENTO_CUENTA_REGRESIVA,     // un número de la cuenta 3-2-1
    EVENTO_YA,                   // termina la preparación y empieza la carrera
    EVENTO_CAMBIO_CARRIL,
    EVENTO_LANZAMIENTO_BOTELLA,  // el Ángel lanza una botella
    EVENTO_IMPACTO_BOTELLA,      // la botella golpea a Terminator
    EVENTO_BOTELLA_FALLADA,      // la botella cae sin golpear
    EVENTO_CAIDA_HUECO,
    EVENTO_PREMIO,               // recoge el premio (empieza el rapidín)
    EVENTO_RAPIDIN_FIN,
    EVENTO_CHOQUE_FATAL,         // choque con un obstáculo fijo
    EVENTO_NIVEL_COMPLETADO,
    EVENTO_NIVEL_PERDIDO,

    // nivel 2
    EVENTO_DISPARO,              // dispara la pistola (aquí va el "hasta la vista baby")
    EVENTO_RECOGER_OBJETO,       // recoge la pistola, el código o una hoja
    EVENTO_ALARMA,               // una cámara lo vio
    EVENTO_GOLPE_JUGADOR,        // un guardia o una cuchilla le quitan una vida
    EVENTO_GUARDIA_ELIMINADO,
    EVENTO_VILLANO_ATURDIDO,     // una bala aturde a Aureliano-Skynet
    EVENTO_PUERTA_ABIERTA,       // la puerta del cuarto de Gabo se abre (código + hojas)
    EVENTO_VILLANO_VE,           // Aureliano-Skynet acaba de ver al jugador (risa / frase del villano)

    // nivel 1, modo difícil
    EVENTO_DINAMITA_IMPACTO,     // la dinamita golpea a Terminator: le suma tiempo al reloj
    EVENTO_ANGEL_CONGELADO       // una bala congela al Ángel
};

#endif // EVENTOJUEGO_H