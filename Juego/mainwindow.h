#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsTextItem>
#include <QGraphicsRectItem>
#include <QGraphicsLineItem>
#include <QGraphicsEllipseItem>
#include <QGraphicsPolygonItem>
#include <QPointF>
#include <QList>
#include <QPixmap>
#include <QRectF>
#include <QTimer>
#include <QElapsedTimer>
#include "Juego.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class GestorAudio;
class QKeyEvent;
class QFocusEvent;
class QResizeEvent;
class QShowEvent;
class QEvent;

// Capa visual del Nivel 1. Solo dibuja el estado de Juego/Nivel: escenario con scroll, sprites, HUD y pantallas de resultado.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void actualizarJuego(); // Un "tick" del temporizador (60 FPS).

private:
    Ui::MainWindow *ui;
    QGraphicsScene *scene;
    QTimer *timer;
    QElapsedTimer reloj;
    Juego juego;
    GestorAudio *audio;   // música y efectos (reacciona a los eventos del nivel)

    // Recursos ya escalados al tamaño con el que se dibujan.
    QPixmap pxTerminator, pxTerminatorAcelerando, pxTerminatorFrenando,
        pxTerminatorGameOver, pxTerminatorPerdioVida, pxTerminatorRapidin;
    QPixmap pxAnciano, pxAnciano2, pxAnciano3, pxAncianoPreparando,
        pxAncianoLanzando, pxAncianoDespues;
    QPixmap pxBotella, pxHueco, pxCaja, pxCono, pxLlanta, pxPremio, pxCorazon, pxPalmera;

    // Escenario.
    QGraphicsRectItem *fondoVerdeBase;
    QGraphicsRectItem *cieloSuperior;
    QGraphicsRectItem *bermaSuperior;
    QGraphicsRectItem *bermaInferior;
    QGraphicsPixmapItem *fondoA;
    QGraphicsPixmapItem *fondoB;
    QGraphicsPixmapItem *carreteraItem;
    QPixmap teselaCarretera;
    QList<QGraphicsItem*> palmeras;
    QList<QGraphicsLineItem*> lineasVelocidad;
    double anchoFondoCompuesto;
    double carreteraBaseX;
    QRectF areaVisibleScene;

    // Personajes.
    QGraphicsItem *jugadorItem;
    QGraphicsItem *ancianoItem;

    // Sprites de las entidades: UNO POR CASILLA del Nivel (mismo índice que los arreglos
    // estaticos[] y armas[]). Se crean una sola vez; una casilla libre solo oculta su sprite.
    QGraphicsPixmapItem *graficosEstaticos[Nivel::MAX_ESTATICOS];
    QGraphicsPixmapItem *graficosArmas[Nivel::MAX_ARMAS];

    // HUD.
    QGraphicsRectItem *panelHud;
    QGraphicsRectItem *barraFondo;
    QGraphicsRectItem *barraRelleno;
    QList<QGraphicsItem*> corazones;
    QGraphicsTextItem *textoTiempo;
    QGraphicsTextItem *textoEstado;
    QGraphicsTextItem *textoRapidin;
    QGraphicsTextItem *textoCuenta;
    QGraphicsTextItem *textoAyuda;

    // Pantalla de resultado.
    QGraphicsRectItem *overlay;
    QGraphicsRectItem *panelResultado;
    QGraphicsTextItem *textoResultado;
    QGraphicsTextItem *textoMotivo;
    QGraphicsTextItem *textoDetalle;
    QGraphicsTextItem *textoReiniciar;

    // Últimos valores dibujados: los textos y las barras solo se rehacen cuando cambian.
    int segundosMostrados = -1;
    int anchoBarraMostrado = -1;
    int estadoMostrado = -1;
    int decimasRapidinMostradas = -1;
    int cuentaMostrada = -1;
    int vidasMostradas = -1;
    double bordeIzqMostrado = 1.0e9;
    double bordeDerMostrado = 1.0e9;
    bool resultadoVisible = false;

    // Pantallas con plantilla (imagen a pantalla completa): SeleccionDificultad, Victoria1, Derrota1,
    // MenuPrincipal, Cargando1 y Cargando2 (cargas de 4 s), Victoria2 y Derrota2. Nivel1 y Nivel2 son juego.
    enum PantallaVisual { SeleccionDificultad, Nivel1, Victoria1, Derrota1, Nivel2, MenuPrincipal,
                          Cargando2, Victoria2, Derrota2, Cargando1 };
    PantallaVisual pantallaVisual = SeleccionDificultad;
    bool esMusicaMenuActual = false;                // ya suena la música del menú (para no reiniciarla)
    bool dificilPendiente = false;                  // dificultad elegida mientras se ve la carga del nivel 1
    QTimer *temporizadorPantalla = nullptr;         // pasa solo de la transición al nivel 2 (4 s)
    double tiempoFinN2 = 0.0;                       // pausa para ver el final del nivel 2 antes de la plantilla
    QGraphicsPixmapItem *pantallaImagen = nullptr;
    QGraphicsPixmapItem *laberintoItem = nullptr;
    QGraphicsPixmapItem *jugadorNivel2Item = nullptr;
    QList<QGraphicsItem*> elementosNivel2;          // panel y texto del menú provisional
    // Las plantillas (imágenes grandes) NO se guardan: se cargan al mostrarse y se liberan al salir.

    // ---- Nivel 1, modo difícil ----
    QPixmap pxDinamita, pxExplosion, pxAncianoCongelado, pxPistolaN1;
    QGraphicsPixmapItem *explosionItem = nullptr;
    QGraphicsEllipseItem *auraHielo = nullptr;
    QGraphicsTextItem *textoCongelado = nullptr;
    QGraphicsTextItem *textoBonusTiempo = nullptr;
    QGraphicsTextItem *textoMunicionN1 = nullptr;
    QGraphicsTextItem *textoModoN1 = nullptr;
    QGraphicsPixmapItem *iconoMunicionN1 = nullptr;
    double tiempoExplosion = 0.0, tiempoAvisoDinamita = 0.0;
    int municionN1Mostrada = -1;

    // ---- Nivel 2 (solo visual: la lógica vive en Nivel) ----
    QPixmap pxMuro, pxPiso;
    QPixmap pxCaminarFrente[2], pxCaminarEspalda[2], pxCaminarLado[4], pxCaminarLadoIzq[4];
    QPixmap pxGuardia[4][4];                        // [0 norte, 1 sur, 2 este, 3 oeste][fotograma]
    QPixmap pxVillano[4][4];                        // [0 norte, 1 sur, 2 este, 3 oeste][fotograma]
    QGraphicsPixmapItem *graficoVillano = nullptr;
    QGraphicsEllipseItem *auraVillano = nullptr;
    QGraphicsEllipseItem *halosN2[Nivel::MAX_ARTEFACTOS] = {};   // brillo bajo cada objeto
    QGraphicsRectItem *alertaN2 = nullptr;                       // destello rojo cuando suena la alarma
    int direccionVillano = 1;
    QPointF posVillanoAnterior;
    bool puertaAbiertaMostrada = false;
    QPixmap pxCamara, pxCodigo, pxHoja, pxCuchilla, pxPistola, pxPuerta, pxBala, pxGabo;
    QGraphicsTextItem *textoObjetivoN2 = nullptr;
    int objetivoN2Mostrado = -1;
    bool gaboLiberadoMostrado = false;

    // Un sprite por casilla de los arreglos del Nivel (mismo índice), creados una sola vez.
    QGraphicsPixmapItem *graficosGuardias[Nivel::MAX_GUARDIAS] = {};
    QGraphicsPixmapItem *graficosArtefactos[Nivel::MAX_ARTEFACTOS] = {};
    QGraphicsPixmapItem *graficosArmasN2[Nivel::MAX_ARMAS] = {};
    QGraphicsLineItem *cadenasN2[Nivel::MAX_ARMAS] = {};       // cadena de la cuchilla
    QGraphicsPolygonItem *conosN2[Nivel::MAX_ARMAS] = {};      // campo de visión de la cámara
    QList<QGraphicsItem*> itemsFijosNivel2;         // siempre visibles mientras se juega el nivel 2
    QList<QGraphicsItem*> itemsDinamicosNivel2;     // su visibilidad la decide cada fotograma
    QList<QGraphicsItem*> corazonesN2;
    QGraphicsRectItem *barraHudN2 = nullptr;
    QGraphicsRectItem *overlayN2 = nullptr;
    QGraphicsPixmapItem *iconoBalasN2 = nullptr;
    QGraphicsPixmapItem *iconoCodigoN2 = nullptr;
    QGraphicsPixmapItem *iconoHojasN2 = nullptr;
    QGraphicsTextItem *textoTiempoN2 = nullptr;
    QGraphicsTextItem *textoBalasN2 = nullptr;
    QGraphicsTextItem *textoCodigoN2 = nullptr;
    QGraphicsTextItem *textoHojasN2 = nullptr;
    QGraphicsTextItem *textoAlarmaN2 = nullptr;
    QGraphicsTextItem *textoCuentaN2 = nullptr;
    QGraphicsTextItem *textoResultadoN2 = nullptr;
    QGraphicsTextItem *textoMotivoN2 = nullptr;
    QGraphicsTextItem *textoReiniciarN2 = nullptr;
    int tiempoN2Mostrado = -1, balasN2Mostradas = -1, codigoN2Mostrado = -1, hojasN2Mostradas = -1;
    int vidasN2Mostradas = -1, cuentaN2Mostrada = -1, resultadoN2Mostrado = -1;
    bool nivel2Construido = false;
    bool teclaW = false, teclaA = false, teclaS = false, teclaD = false;   // teclas de movimiento
    int direccionVisualNivel2 = 0;                  // 0 frente, 1 espalda, 2 derecha, 3 izquierda
    bool nivel2VisualIniciado = false;

    // Animación.
    double scrollRuta;
    double tiempoAnimacion;
    double tiempoParpadeo;
    int vidasAnteriores;
    int estadoAnterior;
    double tiempoImpacto;
    bool efectoChoqueActivo;

    // Estrellas del choque: arreglo fijo, creadas una vez y recicladas (vida <= 0 = libre).
    static constexpr int MAX_ESTRELLAS = 24;
    struct EstrellaVisual { QGraphicsPolygonItem *item = nullptr; QPointF velocidad; double vida = 0.0; };
    EstrellaVisual estrellas[MAX_ESTRELLAS];

    void cargarRecursos();
    void cargarRecursosNivel2();
    void liberarNivel2Visual();
    void iniciarNivel1(bool dificil);
    void actualizarEfectosDificil(double dt);
    void mostrarPantallaImagen(const QString &ruta, PantallaVisual estado);
    void construirNivel2Visual();
    void construirLaberintoVisual();
    void actualizarNivel2Visual(double dt = 0.0);
    void sincronizarJugadorNivel2();
    void sincronizarGuardiasNivel2();
    void sincronizarVillanoNivel2();
    void sincronizarArtefactosNivel2();
    void sincronizarArmasNivel2();
    void sincronizarHudNivel2();
    void iniciarNivel2Visual();
    void actualizarDireccionNivel2();
    void establecerVisibilidadNivel1(bool visible);
    void establecerVisibilidadNivel2(bool visible);
    void ponerPixmap(QGraphicsPixmapItem *item, const QPixmap &pixmap) const;
    QPixmap cuadroDeTira(const QPixmap &tira, int indice, int total, int ancho, int alto) const;
    const QPixmap &pixmapDeArtefacto(TipoObjetoEstatico tipo) const;
    void construirEscenario();
    void construirHud();
    void construirResultado();
    void reiniciarPartida();

    QPixmap cargarEscalado(const QString &ruta, int ancho, int alto) const;
    QPixmap recortarTransparencia(const QPixmap &origen) const;
    QGraphicsItem *crearSprite(const QPixmap &pixmap, double ancho, double alto,
                               const QColor &colorRespaldo);
    QGraphicsTextItem *crearTexto(int tamano, const QColor &color, bool sombra = false);
    void centrarTexto(QGraphicsTextItem *texto, double centroX, double y);

    void actualizarEscenario(double dt);
    void sincronizarJugador(double dt = 0.0);
    void sincronizarAnciano();
    void sincronizarEntidades();
    void sincronizarHud();
    void sincronizarResultado();
    void crearEfectoColision(bool fatal);
    void actualizarEfectosColision(double dt);
    void ajustarVista();
    void adaptarEscenarioAVista();
    QPixmap cargarSpriteRecortado(const QString &ruta, int ancho, int alto) const;
    const QPixmap &pixmapDeEstatico(TipoObjetoEstatico tipo) const;
    const QPixmap &pixmapDeArma(TipoArma tipo) const;
};

#endif