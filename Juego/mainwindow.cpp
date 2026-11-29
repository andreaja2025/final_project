#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "PersonajePrincipal.h"
#include "Anciano.h"
#include "ObjetosEstaticos.h"
#include "ObjetosArmas.h"
#include "GestorAudio.h"

#include <QBrush>
#include <QColor>
#include <QDebug>
#include <QEvent>
#include <QFont>
#include <QGraphicsDropShadowEffect>
#include <QImage>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QTransform>
#include <QResizeEvent>
#include <QShowEvent>

#include <algorithm>
#include <cmath>

namespace {
constexpr double ANCHO_ESCENA = 1280.0;
constexpr double ALTO_ESCENA = 720.0;
constexpr double Y_CARRETERA = 330.0;          // Borde superior de la carretera.
constexpr double ALTO_CARRETERA = 360.0;       // 3 carriles x 120 px.
constexpr double ANCHO_TESELA = 256.0;         // Ancho del mosaico de carretera.
constexpr double ALTO_FONDO = 300.0;           // Paisaje (parte superior).
constexpr double PARALAJE_FONDO = 0.18;        // El paisaje se mueve más lento.
constexpr int NUM_PALMERAS = 5;
constexpr double SEPARACION_PALMERAS = 300.0;
constexpr int NUM_LINEAS = 9;

// Interruptor del sonido siempre está activo; en el futuro puede venir de una opción.
constexpr bool AUDIO_ACTIVO = true;

constexpr double Z_FONDO = 0, Z_BERMA = 1, Z_CARRETERA = 2, Z_PALMERA = 3,
    Z_ENTIDAD = 10, Z_ANCIANO = 30, Z_BOTELLA = 31,
    Z_LINEAS = 40, Z_HUD = 60, Z_RESULTADO = 80;

// Tiempo máximo de vida de una estrella del choque (segundos).
constexpr double VIDA_ESTRELLA = 0.42;

// Solo cambia la visibilidad si hace falta (evita invalidar el ítem en cada frame).
void mostrar(QGraphicsItem *item, bool visible)
{
    if (item && item->isVisible() != visible)
        item->setVisible(visible);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow),
    scene(new QGraphicsScene(this)), timer(new QTimer(this)),
    fondoVerdeBase(nullptr), cieloSuperior(nullptr),
    bermaSuperior(nullptr), bermaInferior(nullptr),
    fondoA(nullptr), fondoB(nullptr), carreteraItem(nullptr),
    anchoFondoCompuesto(0.0), carreteraBaseX(0.0),
    areaVisibleScene(0.0, 0.0, ANCHO_ESCENA, ALTO_ESCENA),
    jugadorItem(nullptr), ancianoItem(nullptr),
    panelHud(nullptr), barraFondo(nullptr), barraRelleno(nullptr),
    textoTiempo(nullptr), textoEstado(nullptr), textoRapidin(nullptr),
    textoCuenta(nullptr), textoAyuda(nullptr),
    overlay(nullptr), panelResultado(nullptr), textoResultado(nullptr),
    textoMotivo(nullptr), textoDetalle(nullptr), textoReiniciar(nullptr),
    scrollRuta(0.0), tiempoAnimacion(0.0), tiempoParpadeo(0.0), vidasAnteriores(3),
    estadoAnterior(PREPARACION), tiempoImpacto(0.0), efectoChoqueActivo(false)
{
    ui->setupUi(this);
    setWindowTitle("Operación Macondo | Nivel 1");

    // La música empieza sola apenas se crea el gestor de audio.
    audio = new GestorAudio(AUDIO_ACTIVO, this);

    // Casi todo se mueve en cada frame: un índice espacial solo estorba, y repintar la
    // vista completa es más barato que calcular regiones sucias.
    scene->setItemIndexMethod(QGraphicsScene::NoIndex);
    scene->setSceneRect(0, 0, ANCHO_ESCENA, ALTO_ESCENA);
    ui->graphicsView->setScene(scene);
    ui->graphicsView->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    ui->graphicsView->installEventFilter(this);
    ui->graphicsView->setFrameShape(QFrame::NoFrame);
    ui->graphicsView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->graphicsView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->graphicsView->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    ui->graphicsView->setBackgroundBrush(QBrush(QColor(74, 98, 38)));
    // El teclado lo recibe la ventana (la vista no debe desplazar la escena con las flechas).
    ui->graphicsView->setFocusPolicy(Qt::NoFocus);
    setFocusPolicy(Qt::StrongFocus);

    cargarRecursos();
    construirEscenario();

    juego.iniciar();

    construirHud();
    construirResultado();
    mostrarPantallaImagen(pxMenu, MenuPrincipal);   // el juego abre en el menú principal

    PersonajePrincipal *jugador = juego.getNivel().getJugador();
    vidasAnteriores = jugador ? jugador->getVida() : 3;

    connect(timer, &QTimer::timeout, this, &MainWindow::actualizarJuego);
    timer->setTimerType(Qt::PreciseTimer);
    reloj.start();
    timer->start(16);

    resize(1100, 620);
    setFocus();
    sincronizarJugador();
    sincronizarAnciano();
    sincronizarHud();
    sincronizarResultado();
}

MainWindow::~MainWindow()
{
    timer->stop();
    delete ui;
}

// ---------------------------------------------------------------- recursos

QPixmap MainWindow::cargarEscalado(const QString &ruta, int ancho, int alto) const
{
    const QPixmap original(ruta);
    if (original.isNull()) {
        qWarning() << "No se pudo cargar el recurso" << ruta;
        return QPixmap();
    }
    return original.scaled(ancho, alto, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// Elimina los márgenes transparentes para que el sprite coincida con su caja de colisión.
QPixmap MainWindow::recortarTransparencia(const QPixmap &origen) const
{
    if (origen.isNull())
        return origen;

    const QImage img = origen.toImage().convertToFormat(QImage::Format_ARGB32);
    int minX = img.width(), minY = img.height(), maxX = -1, maxY = -1;

    for (int y = 0; y < img.height(); ++y) {
        const QRgb *fila = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(fila[x]) > 20) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }

    if (maxX < minX || maxY < minY)
        return origen;
    return origen.copy(minX, minY, maxX - minX + 1, maxY - minY + 1);
}

void MainWindow::cargarRecursos()
{
    // Todos los estados del protagonista se recortan y normalizan a un tamaño equivalente.
    pxTerminator = cargarSpriteRecortado(":/terminator.png", 150, 130);
    pxTerminatorAcelerando = cargarSpriteRecortado(":/terminator_acelerando_limpio.png", 150, 130);
    pxTerminatorFrenando = cargarSpriteRecortado(":/terminator_frenando.png", 150, 130);
    pxTerminatorGameOver = cargarSpriteRecortado(":/terminator_gameover.png", 150, 130);
    pxTerminatorPerdioVida = cargarSpriteRecortado(":/terminator_perdio1vida.png", 150, 130);
    pxTerminatorRapidin = cargarSpriteRecortado(":/terminator_rapidin.png", 150, 130);
    pxAnciano  = cargarSpriteRecortado(":/anciano.png", 150, 150);
    pxAnciano2 = cargarSpriteRecortado(":/anciano2.png", 150, 150);
    pxAnciano3 = cargarSpriteRecortado(":/anciano3.png", 150, 150);
    pxAncianoPreparando = cargarSpriteRecortado(":/anciano_preparando_lanzamiento.png", 150, 150);
    pxAncianoLanzando = cargarSpriteRecortado(":/anciano_pleno_lanzamiento.png", 150, 150);
    pxAncianoDespues = cargarSpriteRecortado(":/anciano_ya_lanzo.png", 150, 150);
    pxBotella  = cargarEscalado(":/botella.png", 24, 48);
    pxHueco    = cargarEscalado(":/hueco.png", 100, 42);
    pxCaja     = cargarEscalado(":/caja.png", 64, 64);
    pxCono     = cargarEscalado(":/cono.png", 46, 62);
    pxLlanta   = cargarEscalado(":/llanta.png", 60, 60);
    pxPremio   = cargarEscalado(":/premio.png", 46, 46);
    pxCorazon  = cargarEscalado(":/corazon.png", 36, 36);
    pxPalmera  = cargarEscalado(":/palmera.png", 70, 140);
    pxMenu = QPixmap(":/menu_principal.png");
    pxDificultad = QPixmap(":/dificultad.png");
    pxVictoria1 = QPixmap(":/victoria_nivel1.png");
    pxDerrota1 = QPixmap(":/gameover_nivel1.png");
    pxCargando2 = QPixmap(":/cargando_nivel2.png");

    // ---- Nivel 2: todo se carga ya escalado al tamaño con el que se dibuja ----
    const int T = Nivel::TAMANO_CELDA;
    pxMuro = cargarEscalado(":/muro.png", T, T);
    pxPiso = cargarEscalado(":/piso.png", T, T);

    const QPixmap tiraFrente(":/n2_caminar_frente.png");
    const QPixmap tiraEspalda(":/n2_caminar_espalda.png");
    const QPixmap tiraLado(":/n2_caminar_lado.png");
    for (int i = 0; i < 2; ++i) {
        pxCaminarFrente[i] = cuadroDeTira(tiraFrente, i, 2, 48, 56);
        pxCaminarEspalda[i] = cuadroDeTira(tiraEspalda, i, 2, 48, 56);
    }
    for (int i = 0; i < 4; ++i) {
        pxCaminarLado[i] = cuadroDeTira(tiraLado, i, 4, 48, 56);
        // El arte mira siempre a la derecha: hacia la izquierda se usa el espejo.
        pxCaminarLadoIzq[i] = pxCaminarLado[i].transformed(QTransform().scale(-1, 1));
    }

    const char *tirasGuardia[4] = {":/guardia_norte.png", ":/guardia_sur.png",
                                   ":/guardia_este.png", ":/guardia_oeste.png"};
    for (int d = 0; d < 4; ++d) {
        const QPixmap tira(tirasGuardia[d]);
        for (int f = 0; f < 4; ++f)
            pxGuardia[d][f] = cuadroDeTira(tira, f, 4, 48, 56);
    }

    const char *tirasVillano[4] = {":/villano_norte.png", ":/villano_sur.png",
                                   ":/villano_este.png", ":/villano_oeste.png"};
    for (int d = 0; d < 4; ++d) {
        const QPixmap tira(tirasVillano[d]);
        for (int f = 0; f < 4; ++f)
            pxVillano[d][f] = cuadroDeTira(tira, f, 4, 50, 58);
    }

    pxCamara = QPixmap(":/camara.png").scaledToHeight(30, Qt::SmoothTransformation);
    pxCodigo = QPixmap(":/codigo.png").scaledToHeight(32, Qt::SmoothTransformation);
    pxHoja = QPixmap(":/hoja.png").scaledToHeight(30, Qt::SmoothTransformation);
    pxCuchilla = QPixmap(":/cuchilla.png").scaledToHeight(30, Qt::SmoothTransformation);
    pxPistola = QPixmap(":/pistola.png").scaledToHeight(24, Qt::SmoothTransformation);
    pxPuerta = QPixmap(":/puerta.png").scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    // La bala se dibuja por código (un punto brillante con halo).
    pxBala = QPixmap(14, 14);
    pxBala.fill(Qt::transparent);
    {
        QPainter pintor(&pxBala);
        pintor.setRenderHint(QPainter::Antialiasing, true);
        pintor.setPen(Qt::NoPen);
        pintor.setBrush(QColor(255, 170, 40, 150));
        pintor.drawEllipse(0, 0, 14, 14);
        pintor.setBrush(QColor(255, 245, 170));
        pintor.drawEllipse(3, 3, 8, 8);
    }

    // Si falta un recurso de las entidades se usa un rectángulo de color del mismo tamaño,
    // para que el juego siga siendo jugable (los sprites 1 a 1 siempre son QPixmap).
    auto conRespaldo = [](QPixmap &px, int ancho, int alto, const QColor &color) {
        if (!px.isNull())
            return;
        px = QPixmap(ancho, alto);
        px.fill(color);
    };
    conRespaldo(pxBotella, 24, 48, QColor(40, 150, 70));
    conRespaldo(pxHueco, 100, 42, QColor(20, 20, 20));
    conRespaldo(pxCaja, 64, 64, QColor(180, 120, 60));
    conRespaldo(pxCono, 46, 62, QColor(240, 120, 30));
    conRespaldo(pxLlanta, 60, 60, QColor(30, 30, 30));
    conRespaldo(pxPremio, 46, 46, QColor(255, 210, 40));

    // Respaldo del nivel 2: si falta un recurso se ve un rectángulo del mismo tamaño.
    conRespaldo(pxMuro, T, T, QColor(110, 60, 50));
    conRespaldo(pxPiso, T, T, QColor(130, 82, 60));
    for (int i = 0; i < 2; ++i) {
        conRespaldo(pxCaminarFrente[i], 48, 56, QColor(60, 60, 200));
        conRespaldo(pxCaminarEspalda[i], 48, 56, QColor(60, 60, 200));
    }
    for (int i = 0; i < 4; ++i) {
        conRespaldo(pxCaminarLado[i], 48, 56, QColor(60, 60, 200));
        conRespaldo(pxCaminarLadoIzq[i], 48, 56, QColor(60, 60, 200));
        for (int d = 0; d < 4; ++d)
            conRespaldo(pxGuardia[d][i], 48, 56, QColor(200, 50, 50));
    }
    for (int d = 0; d < 4; ++d)
        for (int f = 0; f < 4; ++f)
            conRespaldo(pxVillano[d][f], 50, 58, QColor(150, 20, 20));
    conRespaldo(pxCamara, 30, 30, QColor(120, 130, 140));
    conRespaldo(pxCodigo, 32, 32, QColor(60, 200, 90));
    conRespaldo(pxHoja, 24, 30, QColor(150, 100, 50));
    conRespaldo(pxCuchilla, 30, 30, QColor(90, 90, 100));
    conRespaldo(pxPistola, 32, 24, QColor(90, 100, 120));
    conRespaldo(pxPuerta, 40, 40, QColor(120, 120, 130));
}

QPixmap MainWindow::cuadroDeTira(const QPixmap &tira, int indice, int total, int ancho, int alto) const
{
    if (tira.isNull() || total <= 0)
        return QPixmap();
    const int anchoCuadro = tira.width() / total;
    return tira.copy(indice * anchoCuadro, 0, anchoCuadro, tira.height())
        .scaled(ancho, alto, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

void MainWindow::ponerPixmap(QGraphicsPixmapItem *item, const QPixmap &pixmap) const
{
    // Solo se cambia la imagen si realmente es otra (cacheKey identifica el pixmap).
    if (item && !pixmap.isNull() && item->pixmap().cacheKey() != pixmap.cacheKey())
        item->setPixmap(pixmap);
}

const QPixmap &MainWindow::pixmapDeArtefacto(TipoObjetoEstatico tipo) const
{
    switch (tipo) {
    case HOJA:    return pxHoja;
    case CODIGO:  return pxCodigo;
    case PISTOLA: return pxPistola;
    case PUERTA:  return pxPuerta;
    default:      break;
    }
    return pxCaja;
}

const QPixmap &MainWindow::pixmapDeEstatico(TipoObjetoEstatico tipo) const
{
    switch (tipo) {
    case CAJA:   return pxCaja;
    case CONO:   return pxCono;
    case LLANTA: return pxLlanta;
    case PREMIO: return pxPremio;
    }
    return pxCaja;
}

const QPixmap &MainWindow::pixmapDeArma(TipoArma tipo) const
{
    return tipo == BOTELLA ? pxBotella : pxHueco;
}

QPixmap MainWindow::cargarSpriteRecortado(const QString &ruta, int ancho, int alto) const
{
    const QPixmap recortado = recortarTransparencia(QPixmap(ruta));
    if (recortado.isNull()) return QPixmap();
    const QPixmap escalado = recortado.scaled(ancho, alto, Qt::KeepAspectRatio,
                                              Qt::SmoothTransformation);
    QPixmap lienzo(ancho, alto);
    lienzo.fill(Qt::transparent);
    QPainter painter(&lienzo);
    painter.drawPixmap((ancho-escalado.width())/2, (alto-escalado.height())/2, escalado);
    painter.end();
    return lienzo;
}

QGraphicsItem *MainWindow::crearSprite(const QPixmap &pixmap, double ancho, double alto,
                                       const QColor &colorRespaldo)
{
    if (!pixmap.isNull())
        return scene->addPixmap(pixmap);

    // Si falta el recurso se dibuja un rectángulo para que el juego siga siendo jugable.
    return scene->addRect(0, 0, ancho, alto, QPen(Qt::black), QBrush(colorRespaldo));
}

QGraphicsTextItem *MainWindow::crearTexto(int tamano, const QColor &color, bool sombra)
{
    auto *texto = scene->addText(QString(), QFont("Arial", tamano, QFont::Bold));
    texto->setDefaultTextColor(color);
    if (sombra) {
        auto *efecto = new QGraphicsDropShadowEffect;
        efecto->setOffset(3, 3);
        efecto->setBlurRadius(5);
        efecto->setColor(QColor(0, 0, 0, 220));
        texto->setGraphicsEffect(efecto);
    }
    return texto;
}

void MainWindow::centrarTexto(QGraphicsTextItem *texto, double centroX, double y)
{
    texto->setPos(centroX - texto->boundingRect().width() / 2.0, y);
}

// ---------------------------------------------------------------- escenario

void MainWindow::construirEscenario()
{
    scene->setBackgroundBrush(QBrush(QColor(74, 98, 38)));
    fondoVerdeBase = scene->addRect(-600, -20, ANCHO_ESCENA + 1200, ALTO_ESCENA + 40,
                                    Qt::NoPen, QBrush(QColor(74, 98, 38)));
    fondoVerdeBase->setZValue(-100);

    // Paisaje: dos copias (normal + espejada) para que el bucle no tenga costura.
    QImage paisaje(":/fondo.png");
    QColor colorCielo(70, 56, 86);
    if (!paisaje.isNull()) {
        colorCielo = paisaje.pixelColor(paisaje.width() / 2, 0);
        const int ancho = qRound(paisaje.width() * ALTO_FONDO / paisaje.height());
        paisaje = paisaje.scaled(ancho, qRound(ALTO_FONDO), Qt::IgnoreAspectRatio,
                                 Qt::SmoothTransformation);
        QPixmap compuesto(ancho * 2, paisaje.height());
        QPainter pintor(&compuesto);
        pintor.drawImage(0, 0, paisaje);
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        pintor.drawImage(ancho, 0, paisaje.flipped(Qt::Horizontal));
#else
        pintor.drawImage(ancho, 0, paisaje.mirrored(true, false));
#endif
        pintor.end();

        anchoFondoCompuesto = compuesto.width();
        fondoA = scene->addPixmap(compuesto);
        fondoB = scene->addPixmap(compuesto);
        fondoA->setZValue(Z_FONDO);
        fondoB->setZValue(Z_FONDO);
    } else {
        qWarning() << "No se pudo cargar :/fondo.png";
    }

    cieloSuperior = scene->addRect(0, -100, ANCHO_ESCENA, 102, Qt::NoPen, QBrush(colorCielo));
    cieloSuperior->setZValue(-90);
    cieloSuperior->setVisible(false);

    // Bermas (franjas de tierra/hierba sobre y bajo la carretera).
    bermaSuperior = scene->addRect(0, ALTO_FONDO, ANCHO_ESCENA, Y_CARRETERA - ALTO_FONDO,
                                   QPen(Qt::NoPen), QBrush(QColor(98, 122, 48)));
    bermaInferior = scene->addRect(0, Y_CARRETERA + ALTO_CARRETERA, ANCHO_ESCENA,
                                   ALTO_ESCENA - Y_CARRETERA - ALTO_CARRETERA,
                                   QPen(Qt::NoPen), QBrush(QColor(74, 98, 38)));
    bermaSuperior->setZValue(Z_BERMA);
    bermaInferior->setZValue(Z_BERMA);

    // Carretera: mosaico horizontal (asfalto + separadores discontinuos).
    teselaCarretera = QPixmap(":/carretera.png");
    carreteraBaseX = -ANCHO_TESELA;
    QPixmap carretera(int(ANCHO_ESCENA + 3 * ANCHO_TESELA), int(ALTO_CARRETERA));
    carretera.fill(QColor(48, 50, 58));
    if (!teselaCarretera.isNull()) {
        QPainter pintor(&carretera);
        pintor.drawTiledPixmap(carretera.rect(), teselaCarretera);
        pintor.end();
    } else {
        qWarning() << "No se pudo cargar :/carretera.png";
        carretera.fill(QColor(60, 60, 66));
    }
    carreteraItem = scene->addPixmap(carretera);
    carreteraItem->setPos(carreteraBaseX, Y_CARRETERA);
    carreteraItem->setZValue(Z_CARRETERA);

    // Palmeras junto a la carretera (decoración con movimiento más rápido: profundidad).
    for (int i = 0; i < NUM_PALMERAS; ++i) {
        QGraphicsItem *palma = crearSprite(pxPalmera, 70, 140, QColor(30, 120, 40));
        palma->setZValue(Z_PALMERA);
        palmeras.append(palma);
    }

    // Líneas de velocidad (solo visibles con el premio "rapidín").
    for (int i = 0; i < NUM_LINEAS; ++i) {
        const double y = Y_CARRETERA + 20 + std::fmod(i * 97.0, ALTO_CARRETERA - 40);
        auto *linea = scene->addLine(0, y, 110, y, QPen(QColor(255, 255, 255, 150), 3));
        linea->setZValue(Z_LINEAS);
        linea->setVisible(false);
        lineasVelocidad.append(linea);
    }

    // Personajes.
    jugadorItem = crearSprite(pxTerminator, 140, 130, QColor(40, 60, 200));
    jugadorItem->setZValue(Z_ENTIDAD + 1);
    ancianoItem = crearSprite(pxAnciano, 150, 150, QColor(230, 230, 230));
    ancianoItem->setZValue(Z_ANCIANO);

    // Un sprite por casilla del Nivel, creado una sola vez y oculto hasta que la casilla se active.
    for (int i = 0; i < Nivel::MAX_ESTATICOS; ++i) {
        graficosEstaticos[i] = scene->addPixmap(QPixmap());
        graficosEstaticos[i]->setVisible(false);
    }
    for (int i = 0; i < Nivel::MAX_ARMAS; ++i) {
        graficosArmas[i] = scene->addPixmap(QPixmap());
        graficosArmas[i]->setVisible(false);
    }

    // Estrellas del choque: se crean una vez y se reciclan.
    for (int i = 0; i < MAX_ESTRELLAS; ++i) {
        auto *estrella = scene->addPolygon(QPolygonF(), QPen(QColor(255, 235, 150), 1),
                                           QBrush(QColor(255, 190, 45)));
        estrella->setZValue(95);
        estrella->setVisible(false);
        estrellas[i].item = estrella;
        estrellas[i].vida = 0.0;
    }
}

void MainWindow::construirHud()
{
    panelHud = scene->addRect(0, 0, ANCHO_ESCENA, 70, QPen(Qt::NoPen), QBrush(QColor(0, 0, 0, 150)));
    panelHud->setZValue(Z_HUD);

    const PersonajePrincipal *protagonista = juego.getNivel().getJugador();
    const int vidasMaximas = protagonista ? protagonista->getVidaMaxima() : 3;
    for (int i = 0; i < vidasMaximas; ++i) {
        QGraphicsItem *corazon = crearSprite(pxCorazon, 36, 36, QColor(220, 30, 50));
        corazon->setPos(20 + i * 44, 17);
        corazon->setZValue(Z_HUD + 1);
        corazones.append(corazon);
    }

    textoTiempo = crearTexto(18, Qt::white);
    textoTiempo->setZValue(Z_HUD + 1);

    barraFondo = scene->addRect(0, 0, 420, 10, QPen(Qt::white, 1), QBrush(QColor(60, 60, 60)));
    barraFondo->setPos(ANCHO_ESCENA / 2.0 - 210, 46);
    barraFondo->setZValue(Z_HUD + 1);
    barraRelleno = scene->addRect(0, 0, 0, 10, QPen(Qt::NoPen), QBrush(QColor(80, 200, 90)));
    barraRelleno->setPos(ANCHO_ESCENA / 2.0 - 210, 46);
    barraRelleno->setZValue(Z_HUD + 2);

    textoEstado = crearTexto(14, QColor(255, 230, 120));
    textoEstado->setZValue(Z_HUD + 1);

    textoRapidin = crearTexto(22, QColor(255, 220, 50), true);
    textoRapidin->setZValue(Z_HUD + 1);

    textoCuenta = crearTexto(96, Qt::white, true);
    textoCuenta->setZValue(Z_HUD + 3);

    textoAyuda = crearTexto(18, Qt::white, true);
    textoAyuda->setZValue(Z_HUD + 3);
    // El mensaje de ayuda nunca cambia: se escribe y se centra una sola vez.
    textoAyuda->setPlainText("¡Prepárate!  W = carril superior   S = carril inferior");
    centrarTexto(textoAyuda, ANCHO_ESCENA / 2.0, 270);
}

void MainWindow::construirResultado()
{
    overlay = scene->addRect(0, 0, ANCHO_ESCENA, ALTO_ESCENA, QPen(Qt::NoPen),
                             QBrush(QColor(0, 0, 0, 170)));
    overlay->setZValue(Z_RESULTADO);

    panelResultado = scene->addRect(340, 190, 600, 320, QPen(QColor(240, 200, 60), 4),
                                    QBrush(QColor(28, 28, 36, 235)));
    panelResultado->setZValue(Z_RESULTADO + 1);

    textoResultado = crearTexto(34, Qt::white);
    textoMotivo = crearTexto(17, QColor(235, 235, 235));
    textoDetalle = crearTexto(15, QColor(200, 200, 200));
    textoReiniciar = crearTexto(18, QColor(255, 230, 120));
    for (QGraphicsTextItem *t : {textoResultado, textoMotivo, textoDetalle, textoReiniciar})
        t->setZValue(Z_RESULTADO + 2);

    overlay->setVisible(false);
    panelResultado->setVisible(false);
    textoResultado->setVisible(false);
    textoMotivo->setVisible(false);
    textoDetalle->setVisible(false);
    textoReiniciar->setVisible(false);
}

// ---------------------------------------------------------------- ciclo de juego



void MainWindow::crearEfectoColision(bool fatal)
{
    const PersonajePrincipal *jugador = juego.getNivel().getJugador();
    if (!jugador) return;
    const QPointF centro(jugador->getCentroX(), jugador->getY()+jugador->getAlto()/2.0);
    const int cantidad = fatal ? 12 : 7;

    // La forma de la estrella es la misma para todas: se calcula una sola vez.
    QPolygonF forma;
    const double radio = fatal ? 8.0 : 6.0;
    for (int k=0; k<10; ++k) {
        const double a=-1.57079632679+k*3.14159265359/5.0;
        const double rr=(k%2==0)?radio:radio*0.42;
        forma << QPointF(std::cos(a)*rr,std::sin(a)*rr);
    }

    // Se reciclan las estrellas libres (vida <= 0); si no quedan, el efecto sale con menos.
    int usadas = 0;
    for (int i=0; i<MAX_ESTRELLAS && usadas<cantidad; ++i) {
        EstrellaVisual &estrella = estrellas[i];
        if (estrella.vida > 0.0) continue;
        const double ang=6.28318530718*usadas/cantidad;
        estrella.item->setPolygon(forma);
        estrella.item->setPos(centro);
        estrella.item->setOpacity(1.0);
        estrella.item->setVisible(true);
        estrella.velocidad=QPointF(std::cos(ang)*105.0,std::sin(ang)*85.0);
        estrella.vida=VIDA_ESTRELLA;
        ++usadas;
    }
}

void MainWindow::actualizarEfectosColision(double dt)
{
    for (int i=0; i<MAX_ESTRELLAS; ++i) {
        EstrellaVisual &estrella = estrellas[i];
        if (estrella.vida <= 0.0) continue;
        estrella.vida-=dt;
        if (estrella.vida<=0.0) {
            estrella.item->setVisible(false);      // casilla libre para el próximo choque
            continue;
        }
        estrella.item->moveBy(estrella.velocidad.x()*dt,estrella.velocidad.y()*dt);
        estrella.item->setOpacity(estrella.vida/VIDA_ESTRELLA);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) { QMainWindow::keyPressEvent(event); return; }
    const int tecla = event->key();
    if (pantallaVisual == SeleccionDificultad) {
        if (tecla == Qt::Key_E) {
            // Siempre se arranca desde cero (si se viene del menú, el nivel tenía otro estado).
            reiniciarPartida();
            pantallaVisual = Nivel1; scene->setSceneRect(0,0,ANCHO_ESCENA,ALTO_ESCENA);
            establecerVisibilidadNivel1(true); mostrarPantallaImagen(QPixmap(), Nivel1);
            mostrar(overlay,false); mostrar(panelResultado,false);
            reloj.restart(); ajustarVista(); return;
        }
        if (tecla == Qt::Key_D) { mostrarPantallaImagen(pxDificultad, SeleccionDificultad); return; }
        if (tecla == Qt::Key_M || tecla == Qt::Key_Escape) { mostrarPantallaImagen(pxMenu, MenuPrincipal); return; }
    } else if (pantallaVisual == Victoria1) {
        if (tecla == Qt::Key_N) { mostrarPantallaImagen(pxCargando2, Nivel2); QTimer::singleShot(900,this,[this]{ iniciarNivel2Visual(); }); return; }
        if (tecla == Qt::Key_M) { mostrarPantallaImagen(pxMenu, MenuPrincipal); return; }
    } else if (pantallaVisual == Derrota1) {
        if (tecla == Qt::Key_R) { scene->setSceneRect(0,0,ANCHO_ESCENA,ALTO_ESCENA); establecerVisibilidadNivel1(true); pantallaVisual=Nivel1; reiniciarPartida(); mostrarPantallaImagen(QPixmap(), Nivel1); mostrar(overlay,false); resultadoVisible=false; ajustarVista(); return; }
        if (tecla == Qt::Key_M) { mostrarPantallaImagen(pxMenu, MenuPrincipal); return; }
    } else if (pantallaVisual == MenuPrincipal) {
        // 1 = nivel 1 (pasa por la selección de dificultad), 2 = nivel 2 (pantalla de carga).
        if (tecla == Qt::Key_1) { mostrarPantallaImagen(pxDificultad, SeleccionDificultad); return; }
        if (tecla == Qt::Key_2) {
            mostrarPantallaImagen(pxCargando2, Nivel2);
            QTimer::singleShot(900, this, [this]{ if (pantallaVisual == Nivel2 && !nivel2VisualIniciado) iniciarNivel2Visual(); });
            return;
        }
    } else if (pantallaVisual == Nivel2) {
        if (!nivel2VisualIniciado) { QMainWindow::keyPressEvent(event); return; }   // pantalla de carga
        const EstadoNivel estado = juego.getNivel().getEstado();
        if (estado == COMPLETADO || estado == PERDIDO) {
            if (tecla == Qt::Key_R) { reiniciarNivel2Visual(); return; }
            if (tecla == Qt::Key_M) { mostrarPantallaImagen(pxMenu, MenuPrincipal); return; }
        } else {
            // El movimiento se calcula con las teclas que siguen presionadas (ver keyReleaseEvent).
            if (tecla == Qt::Key_W || tecla == Qt::Key_Up)         { teclaW = true; actualizarDireccionNivel2(); return; }
            else if (tecla == Qt::Key_S || tecla == Qt::Key_Down)  { teclaS = true; actualizarDireccionNivel2(); return; }
            else if (tecla == Qt::Key_A || tecla == Qt::Key_Left)  { teclaA = true; actualizarDireccionNivel2(); return; }
            else if (tecla == Qt::Key_D || tecla == Qt::Key_Right) { teclaD = true; actualizarDireccionNivel2(); return; }
            else if (tecla == Qt::Key_Q) { juego.getNivel().disparar(); return; }
        }
    } else if (pantallaVisual == Nivel1) {
        Nivel &nivel=juego.getNivel();
        if(nivel.getEstado()==COMPLETADO || nivel.getEstado()==PERDIDO) {
            if(tecla==Qt::Key_R) { reiniciarPartida(); return; }
            if(tecla==Qt::Key_M) { mostrarPantallaImagen(pxMenu, MenuPrincipal); return; }
        } else if(tecla==Qt::Key_W || tecla==Qt::Key_Up) { juego.manejarEntrada('W'); return; }
        else if(tecla==Qt::Key_S || tecla==Qt::Key_Down) { juego.manejarEntrada('S'); return; }
    }
    QMainWindow::keyPressEvent(event);
}

// Nivel 2: al soltar una tecla se deja de avanzar en esa dirección (antes solo se registraba
// al presionar, y el personaje seguía caminando para siempre).
void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) { QMainWindow::keyReleaseEvent(event); return; }
    if (pantallaVisual == Nivel2 && nivel2VisualIniciado) {
        const int tecla = event->key();
        bool conocida = true;
        if (tecla == Qt::Key_W || tecla == Qt::Key_Up) teclaW = false;
        else if (tecla == Qt::Key_S || tecla == Qt::Key_Down) teclaS = false;
        else if (tecla == Qt::Key_A || tecla == Qt::Key_Left) teclaA = false;
        else if (tecla == Qt::Key_D || tecla == Qt::Key_Right) teclaD = false;
        else conocida = false;
        if (conocida) { actualizarDireccionNivel2(); return; }
    }
    QMainWindow::keyReleaseEvent(event);
}

// Si la ventana pierde el foco no llegan los "soltar tecla": se detiene al personaje.
void MainWindow::focusOutEvent(QFocusEvent *event)
{
    teclaW = teclaA = teclaS = teclaD = false;
    if (pantallaVisual == Nivel2 && nivel2VisualIniciado)
        juego.manejarMovimiento(0, 0);
    QMainWindow::focusOutEvent(event);
}

void MainWindow::actualizarDireccionNivel2()
{
    const int dx = (teclaD ? 1 : 0) - (teclaA ? 1 : 0);
    const int dy = (teclaS ? 1 : 0) - (teclaW ? 1 : 0);
    juego.manejarMovimiento(dx, dy);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    ajustarVista();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    ajustarVista();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->graphicsView && event->type() == QEvent::Resize) {
        ajustarVista();
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::ajustarVista()
{
    if (!ui->graphicsView || !scene)
        return;

    ui->graphicsView->setTransformationAnchor(QGraphicsView::AnchorViewCenter);
    ui->graphicsView->setResizeAnchor(QGraphicsView::AnchorViewCenter);
    ui->graphicsView->setAlignment(Qt::AlignCenter);
    ui->graphicsView->fitInView(scene->sceneRect(), Qt::KeepAspectRatio);
    adaptarEscenarioAVista();
}

void MainWindow::adaptarEscenarioAVista()
{
    if (!ui->graphicsView || !ui->graphicsView->viewport() || !scene)
        return;

    QRectF vis = ui->graphicsView->mapToScene(ui->graphicsView->viewport()->rect()).boundingRect();
    if (vis.isEmpty() || vis.width() <= 0.0 || vis.height() <= 0.0)
        vis = scene->sceneRect();
    areaVisibleScene = vis;

    const double izq = std::min(0.0, vis.left()) - 64.0;
    const double der = std::max(ANCHO_ESCENA, vis.right()) + 64.0;
    const double arriba = std::min(0.0, vis.top()) - 64.0;
    const double abajo = std::max(ALTO_ESCENA, vis.bottom()) + 64.0;
    const double anchoTotal = der - izq;

    if (fondoVerdeBase)
        fondoVerdeBase->setRect(izq, arriba, anchoTotal, abajo - arriba);

    if (cieloSuperior) {
        if (vis.top() < 0.0) {
            cieloSuperior->setRect(izq, arriba, anchoTotal, -arriba + 2.0);
            cieloSuperior->setVisible(true);
        } else {
            cieloSuperior->setVisible(false);
        }
    }

    if (bermaSuperior)
        bermaSuperior->setRect(izq, ALTO_FONDO, anchoTotal, Y_CARRETERA - ALTO_FONDO);
    if (bermaInferior)
        bermaInferior->setRect(izq, Y_CARRETERA + ALTO_CARRETERA,
                               anchoTotal, abajo - (Y_CARRETERA + ALTO_CARRETERA));

    // Mantener siempre >= 1 tesela completa a la izquierda del borde visible y >= 1 a la derecha.
    carreteraBaseX = std::floor(vis.left() / ANCHO_TESELA) * ANCHO_TESELA - ANCHO_TESELA;
    const double anchoNecesario = (der - carreteraBaseX) + 2.0 * ANCHO_TESELA;
    const int numTeselas = std::max(8, int(std::ceil(anchoNecesario / ANCHO_TESELA)));
    const int anchoReq = numTeselas * int(ANCHO_TESELA);

    if (carreteraItem && carreteraItem->pixmap().width() < anchoReq) {
        QPixmap carretera(anchoReq, int(ALTO_CARRETERA));
        carretera.fill(QColor(48, 50, 58));
        if (!teselaCarretera.isNull()) {
            QPainter pintor(&carretera);
            pintor.drawTiledPixmap(carretera.rect(), teselaCarretera);
            pintor.end();
        } else {
            carretera.fill(QColor(60, 60, 66));
        }
        carreteraItem->setPixmap(carretera);
    }

    // Asegura suficientes palmeras si la pantalla es más ancha que el escenario base.
    const double anchoPalmas = std::max(NUM_PALMERAS * SEPARACION_PALMERAS,
                                        anchoTotal + 2.0 * SEPARACION_PALMERAS);
    const int palmasRequeridas = std::max(NUM_PALMERAS, int(std::ceil(anchoPalmas / SEPARACION_PALMERAS)));
    while (palmeras.size() < palmasRequeridas) {
        QGraphicsItem *palma = crearSprite(pxPalmera, 70, 140, QColor(30, 120, 40));
        palma->setZValue(Z_PALMERA);
        palmeras.append(palma);
    }

    if (panelHud)
        panelHud->setRect(izq, arriba, anchoTotal, 70.0 - arriba);
    if (overlay)
        overlay->setRect(izq, arriba, anchoTotal, abajo - arriba);

    actualizarEscenario(0.0);
    sincronizarHud();
}

void MainWindow::reiniciarPartida()
{
    juego.iniciar(); // Nivel::cargar() deja jugador, ángel, objetos y tiempos en limpio.
    estadoAnterior = PREPARACION; tiempoImpacto = 0.0;

    // Los sprites no se destruyen: solo se ocultan hasta que sus casillas vuelvan a activarse.
    for (int i = 0; i < Nivel::MAX_ESTATICOS; ++i)
        graficosEstaticos[i]->setVisible(false);
    for (int i = 0; i < Nivel::MAX_ARMAS; ++i)
        graficosArmas[i]->setVisible(false);
    for (int i = 0; i < MAX_ESTRELLAS; ++i) {
        estrellas[i].vida = 0.0;
        estrellas[i].item->setVisible(false);
    }

    scrollRuta = 0.0;
    tiempoParpadeo = 0.0;
    resultadoVisible = false;
    PersonajePrincipal *jugador = juego.getNivel().getJugador();
    vidasAnteriores = jugador ? jugador->getVida() : 3;
    reloj.restart();
}

void MainWindow::actualizarJuego()
{
    // Se limita dt para que un tirón (p. ej. al mover la ventana) no atraviese objetos.
    const double dt = std::min(reloj.restart() / 1000.0, 0.05);

    if (pantallaVisual == SeleccionDificultad || pantallaVisual == Victoria1 || pantallaVisual == Derrota1 || pantallaVisual == MenuPrincipal || (pantallaVisual == Nivel2 && !nivel2VisualIniciado)) return;
    juego.actualizar(dt);
    tiempoAnimacion += dt;
    if (pantallaVisual == Nivel2) { actualizarNivel2Visual(); return; }

    // El nivel informa qué pasó (colisiones, premios, fin...) y el audio lo convierte en sonido.
    Nivel &nivel = juego.getNivel();
    for (int i = 0; i < nivel.getNumEventos(); ++i)
        audio->procesarEvento(nivel.getEvento(i));
    nivel.limpiarEventos();

    actualizarEfectosColision(dt);
    actualizarEscenario(dt);
    sincronizarJugador(dt);
    sincronizarAnciano();
    sincronizarEntidades();
    sincronizarHud();
    sincronizarResultado();
}

// ---------------------------------------------------------------- sincronización

void MainWindow::actualizarEscenario(double dt)
{
    const Nivel &nivel = juego.getNivel();
    const bool enMarcha = nivel.getEstado() == PREPARACION || nivel.getEstado() == JUGANDO;
    if (enMarcha)
        scrollRuta += nivel.getVelocidadScroll() * dt;

    // Carretera: desplazamiento cíclico del mosaico adaptado al borde visible.
    if (carreteraItem)
        carreteraItem->setX(carreteraBaseX - std::fmod(scrollRuta, ANCHO_TESELA));

    // Paisaje con paralaje sin costuras incluso en x < 0.
    if (fondoA && fondoB && anchoFondoCompuesto > 0.0) {
        const double base = -std::fmod(scrollRuta * PARALAJE_FONDO, anchoFondoCompuesto);
        const double k = std::floor((areaVisibleScene.left() - base) / anchoFondoCompuesto);
        const double x0 = base + k * anchoFondoCompuesto;
        fondoA->setPos(x0, 0);
        fondoB->setPos(x0 + anchoFondoCompuesto, 0);
    }

    // Palmeras.
    const double xInicioPalmas = std::min(0.0, areaVisibleScene.left()) - 100.0;
    const double vuelta = std::max(1, int(palmeras.size())) * SEPARACION_PALMERAS;
    for (int i = 0; i < palmeras.size(); ++i) {
        double x = std::fmod(i * SEPARACION_PALMERAS - scrollRuta - xInicioPalmas, vuelta);
        if (x < 0)
            x += vuelta;
        palmeras[i]->setPos(xInicioPalmas + x,
                            Y_CARRETERA - 8.0 - palmeras[i]->boundingRect().height()
                                + 10.0 * (i % 2));
    }

    // Líneas de velocidad (solo con el premio activo).
    const PersonajePrincipal *jugador = nivel.getJugador();
    const bool rapidin = enMarcha && jugador && jugador->getEstado() == RAPIDIN;
    const double xInicioLineas = std::min(0.0, areaVisibleScene.left()) - 120.0;
    const double xFinLineas = std::max(ANCHO_ESCENA, areaVisibleScene.right()) + 120.0;
    const double vueltaLineas = std::max(1400.0, xFinLineas - xInicioLineas);
    for (int i = 0; i < lineasVelocidad.size(); ++i) {
        lineasVelocidad[i]->setVisible(rapidin);
        if (rapidin) {
            double x = std::fmod(i * 173.0 - scrollRuta * 1.8 - xInicioLineas, vueltaLineas);
            if (x < 0)
                x += vueltaLineas;
            lineasVelocidad[i]->setX(xInicioLineas + x);
        }
    }
}

void MainWindow::sincronizarJugador(double dt)
{
    PersonajePrincipal *jugador = juego.getNivel().getJugador();
    if (!jugador || !jugadorItem)
        return;

    const QRectF r = jugadorItem->boundingRect();
    const bool enMarcha = juego.getNivel().getEstado() == PREPARACION
                          || juego.getNivel().getEstado() == JUGANDO;

    // Vibración de la moto en marcha: transmite que Terminator va conduciendo.
    const double vibracion = enMarcha ? std::sin(tiempoAnimacion * 38.0) * 1.6 : 0.0;

    // Las ruedas quedan apoyadas en la parte baja de la caja de colisión.
    const double x = jugador->getCentroX() - r.width() / 2.0;
    const double y = jugador->getY() + jugador->getAlto() + 14.0 - r.height() + vibracion;
    jugadorItem->setPos(x, y);

    // Inclinación al cambiar de carril.
    const double restante = jugador->getYCarril(jugador->getCarril()) - jugador->getY();
    jugadorItem->setTransformOriginPoint(r.center());
    const double inclinacionChoque = jugador->estaEnRetroceso() ? -18.0 : 0.0;
    jugadorItem->setRotation(std::clamp(restante * 0.12, -8.0, 8.0) + inclinacionChoque);

    jugadorItem->setZValue(Z_ENTIDAD + jugador->getCentroY() / 1000.0 + 0.5);

    // Parpadeo al recibir daño.
    if (jugador->getVida() < vidasAnteriores) {
        tiempoParpadeo = 0.9;
        tiempoImpacto = 0.75;
        crearEfectoColision(false);
    }
    vidasAnteriores = jugador->getVida();

    const EstadoNivel estadoNivel = juego.getNivel().getEstado();
    estadoAnterior = estadoNivel;

    if (jugador->estaEnRetroceso() && !efectoChoqueActivo) {
        crearEfectoColision(true);
        efectoChoqueActivo = true;
    }
    if (!jugador->estaEnRetroceso()) efectoChoqueActivo = false;

    if (tiempoImpacto > 0.0) tiempoImpacto -= dt;
    QPixmap sprite = pxTerminator;
    if (estadoNivel == PERDIDO || !jugador->estaActiva()) sprite = pxTerminatorGameOver;
    else if (jugador->estaEnRetroceso()) sprite = pxTerminatorPerdioVida;
    else if (tiempoImpacto > 0.0) sprite = pxTerminatorPerdioVida;
    else if (jugador->getEstado() == RAPIDIN) {
        if (jugador->getTiempoEstado() > 3.8) sprite = pxTerminatorAcelerando;
        else if (jugador->getTiempoEstado() < 0.85) sprite = pxTerminatorFrenando;
        else sprite = pxTerminatorRapidin;
    }
    // Solo se cambia el sprite si realmente es otro (cacheKey identifica la imagen).
    if (auto *pix = qgraphicsitem_cast<QGraphicsPixmapItem*>(jugadorItem))
        if (!sprite.isNull() && pix->pixmap().cacheKey() != sprite.cacheKey())
            pix->setPixmap(sprite);

    if (tiempoParpadeo > 0.0) {
        tiempoParpadeo -= dt;
        jugadorItem->setOpacity(std::fmod(tiempoParpadeo * 12.0, 2.0) < 1.0 ? 0.3 : 1.0);
    } else {
        jugadorItem->setOpacity(1.0);
    }
}

void MainWindow::sincronizarAnciano()
{
    const Anciano *anciano = juego.getNivel().getAnciano();
    if (!anciano || !ancianoItem) return;
    const QRectF r=ancianoItem->boundingRect();
    QPixmap frame=pxAnciano;
    if(anciano->getLanzamientoActivo()) {
        const double t=anciano->getTiempoDesdeLanzamiento();
        if(t<0.20) frame=pxAncianoPreparando;
        else if(t<0.42) frame=pxAncianoLanzando;
        else frame=pxAncianoDespues;
    } else {
        const int fase=static_cast<int>(tiempoAnimacion/0.18)%3;
        frame=(fase==0?pxAnciano:(fase==1?pxAnciano2:pxAnciano3));
    }
    if(auto *pix=qgraphicsitem_cast<QGraphicsPixmapItem*>(ancianoItem))
        if(!frame.isNull() && pix->pixmap().cacheKey()!=frame.cacheKey()) pix->setPixmap(frame);
    const double aleteo=std::sin(tiempoAnimacion*7.0);
    ancianoItem->setPos(anciano->getCentroX()-r.width()/2.0,
                        anciano->getCentroY()-r.height()/2.0+aleteo*3.0);
    ancianoItem->setTransformOriginPoint(r.center());
    ancianoItem->setRotation(aleteo*1.5);
}

// Cada casilla del Nivel tiene su sprite (mismo índice). Casilla activa = sprite visible y
// colocado; casilla libre = sprite oculto. No se crea ni se destruye ningún QGraphicsItem.
void MainWindow::sincronizarEntidades()
{
    const Nivel &nivel = juego.getNivel();

    for (int i = 0; i < Nivel::MAX_ESTATICOS; ++i) {
        const ObjetosEstaticos &objeto = nivel.getEstatico(i);
        QGraphicsPixmapItem *grafico = graficosEstaticos[i];

        if (!objeto.estaActiva()) {
            mostrar(grafico, false);
            continue;
        }

        if (!grafico->isVisible()) {
            // Acaba de activarse: se le da su imagen (puede ser otro tipo que la vez anterior).
            grafico->setPixmap(pixmapDeEstatico(objeto.getTipo()));
            grafico->setTransformOriginPoint(grafico->boundingRect().center());
            grafico->setRotation(0.0);
            grafico->setScale(1.0);
            grafico->setVisible(true);
        }

        const QRectF r = grafico->boundingRect();
        grafico->setPos(objeto.getCentroX() - r.width() / 2.0,
                        objeto.getCentroY() - r.height() / 2.0);
        // Los objetos de carriles inferiores se dibujan encima de los superiores.
        grafico->setZValue(Z_ENTIDAD + objeto.getCentroY() / 1000.0);
        if (objeto.esPremio())
            grafico->setScale(1.0 + 0.10 * std::sin(tiempoAnimacion * 8.0));   // el premio "late"
    }

    for (int i = 0; i < Nivel::MAX_ARMAS; ++i) {
        const ObjetosArmas &arma = nivel.getArma(i);
        QGraphicsPixmapItem *grafico = graficosArmas[i];

        if (!arma.estaActiva()) {
            mostrar(grafico, false);
            continue;
        }

        if (!grafico->isVisible()) {
            grafico->setPixmap(pixmapDeArma(arma.getTipo()));
            grafico->setTransformOriginPoint(grafico->boundingRect().center());
            grafico->setRotation(0.0);
            grafico->setScale(1.0);
            grafico->setVisible(true);
        }

        const QRectF r = grafico->boundingRect();
        grafico->setPos(arma.getCentroX() - r.width() / 2.0,
                        arma.getCentroY() - r.height() / 2.0);
        if (arma.esBotella()) {
            grafico->setZValue(Z_BOTELLA);
            grafico->setRotation(tiempoAnimacion * 520.0);      // La botella gira en el aire.
        } else {
            grafico->setZValue(Z_ENTIDAD + arma.getCentroY() / 1000.0);
        }
    }
}

void MainWindow::sincronizarHud()
{
    // Los textos del nivel 1 (cuenta, ayuda...) no deben aparecer sobre otras pantallas.
    if (pantallaVisual != Nivel1)
        return;
    const Nivel &nivel = juego.getNivel();
    const PersonajePrincipal *jugador = nivel.getJugador();
    const EstadoNivel estado = nivel.getEstado();

    // Vidas: los corazones solo se tocan si cambian las vidas o el borde izquierdo visible.
    const double bordeIzqHud = std::min(0.0, areaVisibleScene.left());
    const double bordeDerHud = std::max(ANCHO_ESCENA, areaVisibleScene.right());
    const int vidas = jugador ? jugador->getVida() : 0;
    if (vidas != vidasMostradas || bordeIzqHud != bordeIzqMostrado) {
        vidasMostradas = vidas;
        bordeIzqMostrado = bordeIzqHud;
        for (int i = 0; i < corazones.size(); ++i) {
            corazones[i]->setPos(bordeIzqHud + 20.0 + i * 44.0, 17.0);
            corazones[i]->setOpacity(i < vidas ? 1.0 : 0.2);
        }
    }

    // Tiempo restante: el texto se rehace solo cuando cambia el segundo mostrado.
    const double duracion = nivel.getDuracionNivel();
    const double restante = std::max(0.0, duracion - nivel.getTiempo());
    const int segundos = int(std::ceil(restante));
    if (segundos != segundosMostrados) {
        segundosMostrados = segundos;
        textoTiempo->setPlainText(QString("Tiempo restante: %1 s").arg(segundos));
        centrarTexto(textoTiempo, ANCHO_ESCENA / 2.0, 8);
    }

    // Barra de progreso: solo si cambia en píxeles enteros.
    const int anchoBarra = int(420.0 * std::min(1.0, nivel.getTiempo() / duracion));
    if (anchoBarra != anchoBarraMostrado) {
        anchoBarraMostrado = anchoBarra;
        barraRelleno->setRect(0, 0, anchoBarra, 10);
    }

    // Estado del nivel (y su posición, que depende del borde derecho visible).
    if (int(estado) != estadoMostrado || bordeDerHud != bordeDerMostrado) {
        estadoMostrado = int(estado);
        bordeDerMostrado = bordeDerHud;
        QString etiqueta;
        switch (estado) {
        case PREPARACION: etiqueta = "Preparación"; break;
        case JUGANDO:     etiqueta = "En ruta a Macondo"; break;
        case COMPLETADO:  etiqueta = "Nivel completado"; break;
        case PERDIDO:     etiqueta = "Nivel perdido"; break;
        }
        textoEstado->setPlainText(etiqueta);
        textoEstado->setPos(bordeDerHud - textoEstado->boundingRect().width() - 20.0, 20.0);
    }

    // Premio rapidín: el texto cambia cada décima de segundo.
    const bool rapidin = estado == JUGANDO && jugador && jugador->getEstado() == RAPIDIN;
    mostrar(textoRapidin, rapidin);
    if (rapidin) {
        const int decimas = qRound(jugador->getTiempoEstado() * 10.0);
        if (decimas != decimasRapidinMostradas) {
            decimasRapidinMostradas = decimas;
            textoRapidin->setPlainText(QString("¡RAPIDÍN!  %1 s").arg(decimas / 10.0, 0, 'f', 1));
            centrarTexto(textoRapidin, ANCHO_ESCENA / 2.0, 78);
        }
    } else {
        decimasRapidinMostradas = -1;
    }

    // Cuenta regresiva y mensaje "¡YA!": 0 = oculto, 1..3 = número, 100 = "¡YA!".
    int cuenta = 0;
    if (estado == PREPARACION)
        cuenta = std::max(1, int(std::ceil(nivel.getTiempoPreparacion())));
    else if (estado == JUGANDO && nivel.getTiempo() < 0.9)
        cuenta = 100;

    if (cuenta != cuentaMostrada) {
        cuentaMostrada = cuenta;
        mostrar(textoCuenta, cuenta != 0);
        if (cuenta != 0) {
            textoCuenta->setPlainText(cuenta == 100 ? QString("¡YA!") : QString::number(cuenta));
            centrarTexto(textoCuenta, ANCHO_ESCENA / 2.0, 120);
        }
    }
    mostrar(textoAyuda, estado == PREPARACION);
}

void MainWindow::sincronizarResultado()
{
    const Nivel &nivel = juego.getNivel();
    const bool terminado = nivel.getEstado() == COMPLETADO || nivel.getEstado() == PERDIDO;

    // Solo se actúa cuando la pantalla de resultado aparece o desaparece.
    if (terminado == resultadoVisible)
        return;
    resultadoVisible = terminado;
    if (pantallaVisual != Nivel1) return;
    if (terminado) { mostrarPantallaImagen(nivel.completado() ? pxVictoria1 : pxDerrota1, nivel.completado() ? Victoria1 : Derrota1); return; }

    overlay->setVisible(terminado);
    panelResultado->setVisible(terminado);
    textoResultado->setVisible(terminado);
    textoMotivo->setVisible(terminado);
    textoDetalle->setVisible(terminado);
    textoReiniciar->setVisible(terminado);

    if (!terminado)
        return;

    const int duracion = int(nivel.getDuracionNivel());
    if (nivel.completado()) {
        textoResultado->setDefaultTextColor(QColor(120, 230, 120));
        textoResultado->setPlainText("¡NIVEL COMPLETADO!");
        textoMotivo->setPlainText(QString("¡Felicidades! Terminator sobrevivió los %1 segundos")
                                      .arg(duracion));
        textoDetalle->setPlainText("de recorrido y llegó a Macondo.");
    } else {
        textoResultado->setDefaultTextColor(QColor(240, 90, 80));
        textoResultado->setPlainText("¡NIVEL PERDIDO!");
        if (nivel.getMotivoDerrota() == OBSTACULO_ESTATICO)
            textoMotivo->setPlainText("Terminator chocó con un obstáculo fijo.");
        else
            textoMotivo->setPlainText("Terminator se quedó sin vidas.");
        textoDetalle->setPlainText(QString("Sobrevivió %1 de %2 segundos.")
                                       .arg(int(nivel.getTiempo())).arg(duracion));
    }
    textoReiniciar->setPlainText("Presiona R (o Enter) para reiniciar el Nivel 1");

    const double cx = ANCHO_ESCENA / 2.0;
    centrarTexto(textoResultado, cx, 225);
    centrarTexto(textoMotivo, cx, 310);
    centrarTexto(textoDetalle, cx, 345);
    centrarTexto(textoReiniciar, cx, 440);
}


void MainWindow::establecerVisibilidadNivel1(bool visible)
{
    // Oculta/restaura el conjunto visual del Nivel 1 como una unidad para evitar
    // que sus fondos, HUD o entidades se filtren detrás de transiciones/Nivel 2.
    // Declarar explícitamente todos los elementos como QGraphicsItem* evita
    // que MinGW intente deducir un initializer_list con tipos derivados mixtos.
    const QList<QGraphicsItem*> elementosNivel1 = {
        static_cast<QGraphicsItem*>(fondoVerdeBase),
        static_cast<QGraphicsItem*>(cieloSuperior),
        static_cast<QGraphicsItem*>(bermaSuperior),
        static_cast<QGraphicsItem*>(bermaInferior),
        static_cast<QGraphicsItem*>(fondoA),
        static_cast<QGraphicsItem*>(fondoB),
        static_cast<QGraphicsItem*>(carreteraItem),
        static_cast<QGraphicsItem*>(jugadorItem),
        static_cast<QGraphicsItem*>(ancianoItem),
        static_cast<QGraphicsItem*>(panelHud),
        static_cast<QGraphicsItem*>(barraFondo),
        static_cast<QGraphicsItem*>(barraRelleno),
        static_cast<QGraphicsItem*>(textoTiempo),
        static_cast<QGraphicsItem*>(textoEstado),
        static_cast<QGraphicsItem*>(textoRapidin),
        static_cast<QGraphicsItem*>(textoCuenta),
        static_cast<QGraphicsItem*>(textoAyuda)
    };
    for (QGraphicsItem *item : elementosNivel1)
        mostrar(item, visible);
    if (!visible) {
        for (QGraphicsItem *item : palmeras) mostrar(item, false);
        for (QGraphicsItem *item : lineasVelocidad) mostrar(item, false);
        for (QGraphicsItem *item : corazones) mostrar(item, false);
        for (int i = 0; i < Nivel::MAX_ESTATICOS; ++i) mostrar(graficosEstaticos[i], false);
        for (int i = 0; i < Nivel::MAX_ARMAS; ++i) mostrar(graficosArmas[i], false);
        for (int i = 0; i < MAX_ESTRELLAS; ++i) mostrar(estrellas[i].item, false);
        mostrar(overlay, false); mostrar(panelResultado, false);
        mostrar(textoResultado, false); mostrar(textoMotivo, false);
        mostrar(textoDetalle, false); mostrar(textoReiniciar, false);
    } else {
        // Estos elementos se ocultan arriba y no están en la lista de arriba: hay que
        // volver a mostrarlos (por eso desaparecían los corazones y las palmeras).
        for (QGraphicsItem *item : palmeras) mostrar(item, true);
        for (QGraphicsItem *item : corazones) mostrar(item, true);
        // Los valores en caché del HUD son de otra pantalla: se fuerza a rehacerlo todo.
        segundosMostrados = anchoBarraMostrado = estadoMostrado = -1;
        decimasRapidinMostradas = cuentaMostrada = vidasMostradas = -1;
        bordeIzqMostrado = bordeDerMostrado = 1.0e9;
        sincronizarJugador(); sincronizarAnciano(); sincronizarEntidades(); sincronizarHud();
        actualizarEscenario(0.0);
    }
}

void MainWindow::mostrarPantallaImagen(const QPixmap &pixmap, PantallaVisual estado)
{
    pantallaVisual = estado;
    if (estado != Nivel2) nivel2VisualIniciado = false;
    else nivel2VisualIniciado = false;
    scene->setSceneRect(0, 0, ANCHO_ESCENA, ALTO_ESCENA);
    establecerVisibilidadNivel1(estado == Nivel1);
    if (pantallaImagen) { scene->removeItem(pantallaImagen); delete pantallaImagen; pantallaImagen = nullptr; }
    establecerVisibilidadNivel2(false);
    // El menú provisional se crea cada vez que se muestra: se elimina el anterior.
    for (QGraphicsItem *item : elementosNivel2) { scene->removeItem(item); delete item; }
    elementosNivel2.clear();
    scene->setBackgroundBrush(QBrush(QColor(74, 98, 38)));
    ui->graphicsView->setBackgroundBrush(QBrush(QColor(74, 98, 38)));
    if (estado != Nivel1) {
        mostrar(overlay, false); mostrar(panelResultado, false);
        mostrar(textoResultado, false); mostrar(textoMotivo, false);
        mostrar(textoDetalle, false); mostrar(textoReiniciar, false);
    }
    if (!pixmap.isNull()) {
        pantallaImagen = scene->addPixmap(pixmap.scaled(1280, 720, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        pantallaImagen->setZValue(200);
        pantallaImagen->setPos(0, 0);
    } else if (estado == MenuPrincipal) {
        auto *panel = scene->addRect(0,0,1280,720,QPen(QColor(255,30,30),3),QBrush(QColor(12,12,20)));
        panel->setZValue(200);
        auto *t = scene->addText("OPERACIÓN MACONDO\n\nPresiona 1 para el Nivel 1\nPresiona 2 para el Nivel 2");
        t->setDefaultTextColor(Qt::white); t->setFont(QFont("Arial",28,QFont::Bold)); t->setPos(270,180); t->setZValue(201);
        elementosNivel2.append(panel); elementosNivel2.append(t);
    }
    ajustarVista();
}

// ---------------------------------------------------------------- nivel 2
// Todo lo del nivel 2 es solo presentación: la lógica (mapa, guardias, trampas, objetos,
// balas, tiempos) vive en Nivel y aquí únicamente se lee para dibujarla. Cada unidad de la
// escena es un píxel del mapa lógico (celdas de TAMANO_CELDA), así lo que se ve coincide
// exactamente con lo que choca.

void MainWindow::iniciarNivel2Visual()
{
    if (pantallaImagen) { scene->removeItem(pantallaImagen); delete pantallaImagen; pantallaImagen = nullptr; }
    nivel2VisualIniciado = true;
    establecerVisibilidadNivel1(false);
    juego.iniciarNivel2();
    pantallaVisual = Nivel2;

    teclaW = teclaA = teclaS = teclaD = false;
    direccionVisualNivel2 = 0;
    tiempoN2Mostrado = balasN2Mostradas = codigoN2Mostrado = hojasN2Mostradas = -1;
    vidasN2Mostradas = cuentaN2Mostrada = resultadoN2Mostrado = -1;
    puertaAbiertaMostrada = false;

    // El escenario mide exactamente lo mismo que el mapa lógico (sin deformar nada).
    scene->setSceneRect(0, 0, Nivel::COLUMNAS_MAPA * Nivel::TAMANO_CELDA,
                        Nivel::FILAS_MAPA * Nivel::TAMANO_CELDA);
    scene->setBackgroundBrush(QBrush(QColor(18, 10, 12)));
    ui->graphicsView->setBackgroundBrush(QBrush(QColor(18, 10, 12)));

    construirNivel2Visual();
    construirLaberintoVisual();
    posVillanoAnterior = QPointF(juego.getNivel().getEnemigo().getX(), juego.getNivel().getEnemigo().getY());
    establecerVisibilidadNivel2(true);
    reloj.restart();
    actualizarNivel2Visual();
    ajustarVista();
}

void MainWindow::reiniciarNivel2Visual()
{
    juego.reiniciarNivelActual();      // vuelve a cargar el nivel 2
    teclaW = teclaA = teclaS = teclaD = false;
    direccionVisualNivel2 = 0;
    puertaAbiertaMostrada = true;          // fuerza a rehacer el brillo de la puerta (rojo)
    tiempoN2Mostrado = balasN2Mostradas = codigoN2Mostrado = hojasN2Mostradas = -1;
    vidasN2Mostradas = cuentaN2Mostrada = resultadoN2Mostrado = -1;
    posVillanoAnterior = QPointF(juego.getNivel().getEnemigo().getX(), juego.getNivel().getEnemigo().getY());
    reloj.restart();
    actualizarNivel2Visual();
}

// Crea (una sola vez) todos los elementos gráficos del nivel 2.
void MainWindow::construirNivel2Visual()
{
    if (nivel2Construido)
        return;
    nivel2Construido = true;

    const double ancho = Nivel::COLUMNAS_MAPA * Nivel::TAMANO_CELDA;
    const double alto = Nivel::FILAS_MAPA * Nivel::TAMANO_CELDA;

    laberintoItem = scene->addPixmap(QPixmap());
    laberintoItem->setZValue(0);
    itemsFijosNivel2.append(laberintoItem);

    // Objetos del laberinto (pistola, código, hojas, puerta), cada uno con un brillo debajo
    // para que se distingan del piso.
    for (int i = 0; i < Nivel::MAX_ARTEFACTOS; ++i) {
        const ObjetosEstaticos &artefacto = juego.getNivel().getArtefacto(i);
        QColor brillo(255, 205, 90);                                   // hojas: dorado
        if (artefacto.getTipo() == CODIGO)  brillo = QColor(80, 255, 150);
        if (artefacto.getTipo() == PISTOLA) brillo = QColor(110, 170, 255);
        if (artefacto.getTipo() == PUERTA)  brillo = QColor(255, 70, 60);
        QRadialGradient gradiente(QPointF(0, 0), 30);
        gradiente.setColorAt(0.0, QColor(brillo.red(), brillo.green(), brillo.blue(), 120));
        gradiente.setColorAt(1.0, QColor(brillo.red(), brillo.green(), brillo.blue(), 0));
        halosN2[i] = scene->addEllipse(-30, -30, 60, 60, QPen(Qt::NoPen), QBrush(gradiente));
        halosN2[i]->setPos(artefacto.getCentroX(), artefacto.getCentroY());
        halosN2[i]->setZValue(4);
        itemsDinamicosNivel2.append(halosN2[i]);

        graficosArtefactos[i] = scene->addPixmap(QPixmap());
        graficosArtefactos[i]->setZValue(5);
        itemsDinamicosNivel2.append(graficosArtefactos[i]);
    }

    // Trampas y balas: por cada casilla de armas hay sprite, cadena (cuchilla) y cono (cámara).
    for (int i = 0; i < Nivel::MAX_ARMAS; ++i) {
        conosN2[i] = scene->addPolygon(QPolygonF(), QPen(Qt::NoPen), QBrush(QColor(255, 210, 60, 60)));
        conosN2[i]->setZValue(6);
        cadenasN2[i] = scene->addLine(0, 0, 0, 0, QPen(QColor(95, 95, 108), 3, Qt::SolidLine, Qt::RoundCap));
        cadenasN2[i]->setZValue(11);
        graficosArmasN2[i] = scene->addPixmap(QPixmap());
        graficosArmasN2[i]->setZValue(12);
        itemsDinamicosNivel2.append(conosN2[i]);
        itemsDinamicosNivel2.append(cadenasN2[i]);
        itemsDinamicosNivel2.append(graficosArmasN2[i]);
    }

    // Guardias.
    for (int i = 0; i < Nivel::MAX_GUARDIAS; ++i) {
        graficosGuardias[i] = scene->addPixmap(QPixmap());
        graficosGuardias[i]->setZValue(20);
        itemsDinamicosNivel2.append(graficosGuardias[i]);
    }

    // Aureliano-Skynet: aura bajo los pies + sprite.
    auraVillano = scene->addEllipse(-18, -7, 36, 14, QPen(Qt::NoPen), QBrush(QColor(255, 30, 30, 110)));
    auraVillano->setZValue(19);
    itemsDinamicosNivel2.append(auraVillano);
    graficoVillano = scene->addPixmap(pxVillano[1][0]);
    graficoVillano->setZValue(23);
    itemsDinamicosNivel2.append(graficoVillano);

    // Terminator.
    jugadorNivel2Item = scene->addPixmap(pxCaminarFrente[0]);
    jugadorNivel2Item->setZValue(21);
    itemsFijosNivel2.append(jugadorNivel2Item);

    // ---- HUD: franja sobre el muro superior ----
    barraHudN2 = scene->addRect(0, 0, ancho, 40, QPen(Qt::NoPen), QBrush(QColor(0, 0, 0, 170)));
    barraHudN2->setZValue(40);
    itemsFijosNivel2.append(barraHudN2);

    const PersonajePrincipal *protagonista = juego.getNivel().getJugador();
    const int vidasMaximas = protagonista ? protagonista->getVidaMaxima() : 3;
    const QPixmap corazon = pxCorazon.isNull() ? QPixmap()
                                               : pxCorazon.scaled(28, 28, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    for (int i = 0; i < vidasMaximas; ++i) {
        QGraphicsItem *vida = crearSprite(corazon, 28, 28, QColor(220, 30, 50));
        vida->setPos(12 + i * 34, 6);
        vida->setZValue(41);
        corazonesN2.append(vida);
        itemsFijosNivel2.append(vida);
    }

    textoTiempoN2 = crearTexto(13, Qt::white);
    textoTiempoN2->setZValue(41);
    itemsFijosNivel2.append(textoTiempoN2);

    iconoBalasN2 = scene->addPixmap(pxPistola.scaledToHeight(20, Qt::SmoothTransformation));
    iconoBalasN2->setPos(790, 10);
    iconoCodigoN2 = scene->addPixmap(pxCodigo.scaledToHeight(24, Qt::SmoothTransformation));
    iconoCodigoN2->setPos(910, 8);
    iconoHojasN2 = scene->addPixmap(pxHoja.scaledToHeight(24, Qt::SmoothTransformation));
    iconoHojasN2->setPos(1020, 8);
    textoBalasN2 = crearTexto(12, Qt::white);
    textoBalasN2->setPos(826, 8);
    textoCodigoN2 = crearTexto(12, Qt::white);
    textoCodigoN2->setPos(946, 8);
    textoHojasN2 = crearTexto(12, Qt::white);
    textoHojasN2->setPos(1054, 8);
    for (QGraphicsItem *item : {static_cast<QGraphicsItem*>(iconoBalasN2), static_cast<QGraphicsItem*>(iconoCodigoN2),
                                static_cast<QGraphicsItem*>(iconoHojasN2), static_cast<QGraphicsItem*>(textoBalasN2),
                                static_cast<QGraphicsItem*>(textoCodigoN2), static_cast<QGraphicsItem*>(textoHojasN2)}) {
        item->setZValue(41);
        itemsFijosNivel2.append(item);
    }

    // ---- Mensajes (alarma, cuenta regresiva y resultado) ----
    textoAlarmaN2 = crearTexto(16, QColor(255, 90, 70), true);
    textoAlarmaN2->setPlainText(QString("¡ALARMA!  -%1 s").arg(int(Nivel::PENALIZACION_ALARMA)));
    centrarTexto(textoAlarmaN2, ancho / 2.0, 46);
    textoAlarmaN2->setZValue(41);
    itemsDinamicosNivel2.append(textoAlarmaN2);

    textoCuentaN2 = crearTexto(72, Qt::white, true);
    textoCuentaN2->setZValue(45);
    itemsDinamicosNivel2.append(textoCuentaN2);

    alertaN2 = scene->addRect(0, 0, ancho, alto, QPen(Qt::NoPen), QBrush(QColor(255, 0, 0, 40)));
    alertaN2->setZValue(35);
    itemsDinamicosNivel2.append(alertaN2);

    overlayN2 = scene->addRect(0, 0, ancho, alto, QPen(Qt::NoPen), QBrush(QColor(0, 0, 0, 175)));
    overlayN2->setZValue(60);
    itemsDinamicosNivel2.append(overlayN2);

    textoResultadoN2 = crearTexto(30, Qt::white, true);
    textoMotivoN2 = crearTexto(15, QColor(235, 235, 235));
    textoReiniciarN2 = crearTexto(14, QColor(255, 230, 120));
    for (QGraphicsTextItem *t : {textoResultadoN2, textoMotivoN2, textoReiniciarN2}) {
        t->setZValue(61);
        itemsDinamicosNivel2.append(t);
    }

    // Todo empieza oculto: establecerVisibilidadNivel2 y la sincronización deciden qué se ve.
    for (QGraphicsItem *item : itemsFijosNivel2) item->setVisible(false);
    for (QGraphicsItem *item : itemsDinamicosNivel2) item->setVisible(false);
}

// Dibuja el laberinto a partir del mapa lógico (misma cuadrícula 25 x 13 que usan las
// colisiones). Se pinta una sola vez: piso con variaciones, sombras junto a las paredes,
// manchas y escombros, lámparas con su charco de luz y un viñeteado oscuro en los bordes.
void MainWindow::construirLaberintoVisual()
{
    if (!laberintoItem)
        return;
    const Nivel &nivel = juego.getNivel();
    const int T = Nivel::TAMANO_CELDA;
    const int ANCHO = Nivel::COLUMNAS_MAPA * T, ALTO = Nivel::FILAS_MAPA * T;

    QPixmap lienzo(ANCHO, ALTO);
    lienzo.fill(QColor(30, 18, 16));
    QPainter pintor(&lienzo);
    pintor.setRenderHint(QPainter::Antialiasing, true);

    // Valor pseudoaleatorio fijo por celda: el laberinto se ve igual en cada partida.
    auto ruido = [](int f, int c, int sal) {
        unsigned v = unsigned(f * 73856093) ^ unsigned(c * 19349663) ^ unsigned(sal * 83492791);
        v = (v ^ (v >> 13)) * 1274126177u;
        return int((v ^ (v >> 16)) & 0xFFFF);
    };

    for (int f = 0; f < Nivel::FILAS_MAPA; ++f) {
        for (int c = 0; c < Nivel::COLUMNAS_MAPA; ++c) {
            const QRect celda(c * T, f * T, T, T);
            if (nivel.getCeldaMapa(f, c) != 0) {
                pintor.drawPixmap(celda, pxMuro);
                const bool borde = (f == 0 || c == 0 || f == Nivel::FILAS_MAPA - 1
                                    || c == Nivel::COLUMNAS_MAPA - 1);
                if (borde)
                    pintor.fillRect(celda, QColor(190, 30, 40, 70));          // borde exterior rojizo
                continue;
            }

            pintor.drawPixmap(celda, pxPiso);
            // Cada baldosa un poco más clara u oscura para romper la repetición.
            const int tono = ruido(f, c, 1) % 60;
            pintor.fillRect(celda, tono < 30 ? QColor(0, 0, 0, 10 + tono) : QColor(255, 190, 140, tono - 30));

            // Sombras de las paredes vecinas (arriba y a la izquierda).
            if (nivel.getCeldaMapa(f - 1, c) != 0) {
                QLinearGradient s(0, celda.top(), 0, celda.top() + 16);
                s.setColorAt(0.0, QColor(0, 0, 0, 150)); s.setColorAt(1.0, QColor(0, 0, 0, 0));
                pintor.fillRect(QRect(celda.left(), celda.top(), T, 16), QBrush(s));
            }
            if (nivel.getCeldaMapa(f, c - 1) != 0) {
                QLinearGradient s(celda.left(), 0, celda.left() + 12, 0);
                s.setColorAt(0.0, QColor(0, 0, 0, 110)); s.setColorAt(1.0, QColor(0, 0, 0, 0));
                pintor.fillRect(QRect(celda.left(), celda.top(), 12, T), QBrush(s));
            }

            // Manchas oscuras y escombros repartidos por el piso.
            const int r = ruido(f, c, 2) % 100;
            if (r < 9) {                                   // mancha de aceite / sangre seca
                pintor.setPen(Qt::NoPen);
                pintor.setBrush(QColor(70, 8, 10, 120));
                pintor.drawEllipse(QPointF(celda.left() + 10 + ruido(f, c, 3) % 28, celda.top() + 10 + ruido(f, c, 4) % 28),
                                   6 + ruido(f, c, 5) % 7, 4 + ruido(f, c, 6) % 5);
            } else if (r < 22) {                           // escombros
                pintor.setPen(Qt::NoPen);
                for (int k = 0; k < 3; ++k) {
                    pintor.setBrush(QColor(70 + k * 12, 48 + k * 8, 40 + k * 6, 200));
                    pintor.drawEllipse(QPointF(celda.left() + 8 + ruido(f, c, 10 + k) % 32,
                                               celda.top() + 8 + ruido(f, c, 20 + k) % 32), 2.5, 2.0);
                }
            }
        }
    }

    // Lámparas colgantes en cruces del laberinto: charco de luz cálida.
    const QPoint lamparas[] = {{5, 5}, {12, 5}, {19, 5}, {3, 11}, {12, 11}, {21, 11},
                               {3, 1}, {12, 1}, {15, 9}, {7, 9}, {21, 3}, {9, 7}};
    for (const QPoint &l : lamparas) {
        const QPointF centro(l.x() * T + T / 2.0, l.y() * T + T / 2.0);
        QRadialGradient luz(centro, 92);
        luz.setColorAt(0.0, QColor(255, 190, 110, 85));
        luz.setColorAt(0.6, QColor(255, 140, 70, 28));
        luz.setColorAt(1.0, QColor(255, 120, 60, 0));
        pintor.setPen(Qt::NoPen);
        pintor.setBrush(QBrush(luz));
        pintor.drawEllipse(centro, 92, 92);
    }

    // Zona de entrada (verde, abajo a la izquierda) y zona de la puerta (rojiza, arriba a la derecha).
    {
        const QPointF entrada(1 * T + T / 2.0, 11 * T + T / 2.0);
        QRadialGradient g(entrada, 70);
        g.setColorAt(0.0, QColor(80, 255, 140, 70)); g.setColorAt(1.0, QColor(80, 255, 140, 0));
        pintor.setBrush(QBrush(g)); pintor.drawEllipse(entrada, 70, 70);
        const QPointF salida(21 * T + T / 2.0, 1 * T + T / 2.0);
        QRadialGradient h(salida, 90);
        h.setColorAt(0.0, QColor(255, 60, 50, 80)); h.setColorAt(1.0, QColor(255, 60, 50, 0));
        pintor.setBrush(QBrush(h)); pintor.drawEllipse(salida, 90, 90);
    }

    // Viñeteado: los bordes del mapa quedan en penumbra y el centro se ve más claro.
    QRadialGradient vineta(QPointF(ANCHO / 2.0, ALTO / 2.0), ANCHO * 0.62);
    vineta.setColorAt(0.0, QColor(0, 0, 0, 0));
    vineta.setColorAt(0.65, QColor(0, 0, 0, 40));
    vineta.setColorAt(1.0, QColor(0, 0, 0, 165));
    pintor.setPen(Qt::NoPen);
    pintor.setBrush(QBrush(vineta));
    pintor.drawRect(0, 0, ANCHO, ALTO);
    pintor.end();

    laberintoItem->setPixmap(lienzo);
    laberintoItem->setPos(0, 0);
}

void MainWindow::establecerVisibilidadNivel2(bool visible)
{
    for (QGraphicsItem *item : itemsFijosNivel2)
        mostrar(item, visible);
    if (!visible) {
        for (QGraphicsItem *item : itemsDinamicosNivel2)
            mostrar(item, false);
    }
    // Al mostrarlo, lo dinámico lo decide cada fotograma en actualizarNivel2Visual().
}

void MainWindow::actualizarNivel2Visual()
{
    Nivel &nivel = juego.getNivel();
    if (nivel.getNumeroNivel() != 2)
        return;

    // El nivel informa qué pasó y el audio lo convierte en sonido (igual que en el nivel 1).
    for (int i = 0; i < nivel.getNumEventos(); ++i)
        audio->procesarEvento(nivel.getEvento(i));
    nivel.limpiarEventos();

    sincronizarArtefactosNivel2();
    sincronizarArmasNivel2();
    sincronizarGuardiasNivel2();
    sincronizarVillanoNivel2();
    sincronizarJugadorNivel2();
    sincronizarHudNivel2();
}

void MainWindow::sincronizarJugadorNivel2()
{
    const Nivel &nivel = juego.getNivel();
    const PersonajePrincipal *p = nivel.getJugador();
    if (!p || !jugadorNivel2Item)
        return;

    // La lógica deja en (vx, vy) hacia dónde avanza; si no hay movimiento se conserva la
    // última orientación y se muestra el fotograma de reposo.
    const double vx = p->getVx(), vy = p->getVy();
    const bool camina = (vx != 0.0 || vy != 0.0) && nivel.getEstado() == JUGANDO;
    if (vx > 0.0)       direccionVisualNivel2 = 2;
    else if (vx < 0.0)  direccionVisualNivel2 = 3;
    else if (vy < 0.0)  direccionVisualNivel2 = 1;
    else if (vy > 0.0)  direccionVisualNivel2 = 0;

    const int paso2 = camina ? int(tiempoAnimacion * 8.0) % 2 : 0;
    const int paso4 = camina ? int(tiempoAnimacion * 10.0) % 4 : 0;
    const QPixmap *frame = &pxCaminarFrente[paso2];
    if (direccionVisualNivel2 == 1)      frame = &pxCaminarEspalda[paso2];
    else if (direccionVisualNivel2 == 2) frame = &pxCaminarLado[paso4];
    else if (direccionVisualNivel2 == 3) frame = &pxCaminarLadoIzq[paso4];
    ponerPixmap(jugadorNivel2Item, *frame);

    // Los pies quedan apoyados en la base de la caja de colisión (30 x 30).
    jugadorNivel2Item->setPos(p->getCentroX() - frame->width() / 2.0,
                              p->getY() + p->getAlto() + 4.0 - frame->height());
    jugadorNivel2Item->setZValue(20.0 + p->getCentroY() / 1000.0 + 0.5);

    // Parpadeo mientras es invulnerable (le acaban de quitar una vida).
    const bool parpadeo = nivel.jugadorInvulnerable()
                          && std::fmod(tiempoAnimacion * 12.0, 2.0) < 1.0;
    jugadorNivel2Item->setOpacity(parpadeo ? 0.35 : 1.0);
}

void MainWindow::sincronizarGuardiasNivel2()
{
    const Nivel &nivel = juego.getNivel();
    for (int i = 0; i < Nivel::MAX_GUARDIAS; ++i) {
        const Guardia &guardia = nivel.getGuardia(i);
        QGraphicsPixmapItem *grafico = graficosGuardias[i];
        if (!guardia.estaActiva()) {
            mostrar(grafico, false);
            continue;
        }

        // Patrullan en línea recta: la dirección sale de su velocidad.
        int direccion = 1;                                   // 0 norte, 1 sur, 2 este, 3 oeste
        if (std::fabs(guardia.getVx()) > std::fabs(guardia.getVy()))
            direccion = guardia.getVx() > 0.0 ? 2 : 3;
        else
            direccion = guardia.getVy() < 0.0 ? 0 : 1;

        const QPixmap &frame = pxGuardia[direccion][(int(tiempoAnimacion * 8.0) + i) % 4];
        ponerPixmap(grafico, frame);
        grafico->setPos(guardia.getCentroX() - frame.width() / 2.0,
                        guardia.getY() + guardia.getAlto() + 4.0 - frame.height());
        grafico->setZValue(20.0 + guardia.getCentroY() / 1000.0);
        mostrar(grafico, true);
    }
}

void MainWindow::sincronizarVillanoNivel2()
{
    const Nivel &nivel = juego.getNivel();
    const Enemigointeligente &enemigo = nivel.getEnemigo();
    if (!enemigo.estaActiva()) {
        mostrar(graficoVillano, false);
        mostrar(auraVillano, false);
        return;
    }

    // Se mueve de celda en celda: la dirección y la animación salen de cuánto avanzó.
    const QPointF actual(enemigo.getX(), enemigo.getY());
    const QPointF delta = actual - posVillanoAnterior;
    posVillanoAnterior = actual;
    const bool camina = std::fabs(delta.x()) + std::fabs(delta.y()) > 0.01;
    if (camina) {
        if (std::fabs(delta.x()) > std::fabs(delta.y()))
            direccionVillano = delta.x() > 0.0 ? 2 : 3;
        else
            direccionVillano = delta.y() < 0.0 ? 0 : 1;
    }

    const QPixmap &frame = pxVillano[direccionVillano][camina ? int(tiempoAnimacion * 8.0) % 4 : 0];
    ponerPixmap(graficoVillano, frame);
    graficoVillano->setPos(enemigo.getCentroX() - frame.width() / 2.0,
                           enemigo.getY() + enemigo.getAlto() + 4.0 - frame.height());
    graficoVillano->setZValue(20.0 + enemigo.getCentroY() / 1000.0 + 0.25);

    // Aturdido: parpadea y el aura se vuelve azul. Con alarma el aura brilla más.
    const bool aturdido = nivel.villanoAturdido();
    graficoVillano->setOpacity(aturdido ? (std::fmod(tiempoAnimacion * 10.0, 2.0) < 1.0 ? 0.45 : 0.85) : 1.0);
    auraVillano->setBrush(QBrush(aturdido ? QColor(80, 140, 255, 130)
                                          : QColor(255, 30, 30, nivel.alarmaActiva() ? 190 : 110)));
    auraVillano->setPos(enemigo.getCentroX(), enemigo.getY() + enemigo.getAlto() + 1.0);
    mostrar(graficoVillano, true);
    mostrar(auraVillano, true);
}

void MainWindow::sincronizarArtefactosNivel2()
{
    const Nivel &nivel = juego.getNivel();
    for (int i = 0; i < Nivel::MAX_ARTEFACTOS; ++i) {
        const ObjetosEstaticos &artefacto = nivel.getArtefacto(i);
        QGraphicsPixmapItem *grafico = graficosArtefactos[i];
        QGraphicsEllipseItem *halo = halosN2[i];
        if (!artefacto.estaActiva()) {                       // recogido (o puerta ya abierta)
            mostrar(grafico, false);
            mostrar(halo, false);
            continue;
        }
        if (halo) {
            mostrar(halo, true);
            halo->setOpacity(0.65 + 0.35 * std::sin(tiempoAnimacion * 3.0 + i));   // late suave
            // La puerta pasa de rojo a verde cuando ya tiene el código y las hojas.
            if (artefacto.getTipo() == PUERTA) {
                const PersonajePrincipal *p = nivel.getJugador();
                const bool lista = p && p->getTieneCodigo() && p->getHojas() >= ObjetosEstaticos::HOJAS_NECESARIAS;
                if (lista != puertaAbiertaMostrada) {
                    puertaAbiertaMostrada = lista;
                    const QColor col = lista ? QColor(80, 255, 130) : QColor(255, 70, 60);
                    QRadialGradient g(QPointF(0, 0), 30);
                    g.setColorAt(0.0, QColor(col.red(), col.green(), col.blue(), 140));
                    g.setColorAt(1.0, QColor(col.red(), col.green(), col.blue(), 0));
                    halo->setBrush(QBrush(g));
                }
            }
        }

        const QPixmap &imagen = pixmapDeArtefacto(artefacto.getTipo());
        ponerPixmap(grafico, imagen);
        // Lo que se puede recoger flota un poco; la puerta se queda quieta.
        const double flotar = artefacto.getTipo() == PUERTA ? 0.0
                                                            : std::sin(tiempoAnimacion * 3.0 + i) * 2.0;
        grafico->setPos(artefacto.getCentroX() - imagen.width() / 2.0,
                        artefacto.getCentroY() - imagen.height() / 2.0 + flotar);
        mostrar(grafico, true);
    }
}

void MainWindow::sincronizarArmasNivel2()
{
    const Nivel &nivel = juego.getNivel();
    for (int i = 0; i < Nivel::MAX_ARMAS; ++i) {
        const ObjetosArmas &arma = nivel.getArma(i);
        QGraphicsPixmapItem *grafico = graficosArmasN2[i];
        QGraphicsLineItem *cadena = cadenasN2[i];
        QGraphicsPolygonItem *cono = conosN2[i];

        const bool activa = arma.estaActiva();
        const bool esCuchilla = activa && arma.getTipo() == CUCHILLA;
        const bool esCamara = activa && arma.getTipo() == CAMARA;
        const bool esBala = activa && arma.getTipo() == BALA;

        mostrar(grafico, esCuchilla || esCamara || esBala);
        mostrar(cadena, esCuchilla);
        mostrar(cono, esCamara);

        if (esCuchilla) {
            // Péndulo: la bola cuelga de su pivote por una cadena.
            ponerPixmap(grafico, pxCuchilla);
            grafico->setPos(arma.getCentroX() - pxCuchilla.width() / 2.0,
                            arma.getCentroY() - pxCuchilla.height() / 2.0);
            grafico->setZValue(12);
            cadena->setLine(arma.getXPivote(), arma.getYPivote(), arma.getCentroX(), arma.getCentroY());
        } else if (esCamara) {
            // Cámara giratoria: el cono muestra hacia dónde mira y hasta dónde alcanza.
            const double px = arma.getXPivote(), py = arma.getYPivote();
            ponerPixmap(grafico, pxCamara);
            grafico->setPos(px - pxCamara.width() / 2.0, py - pxCamara.height() / 2.0);
            grafico->setZValue(12);

            const double mitad = ObjetosArmas::CAMPO_VISION / 2.0;
            const double radio = arma.getAlcance();
            const int pasos = 10;
            QPolygonF forma;
            forma << QPointF(px, py);
            for (int k = 0; k <= pasos; ++k) {
                const double ang = arma.getAngulo() - mitad + (2.0 * mitad) * k / pasos;
                forma << QPointF(px + radio * std::cos(ang), py + radio * std::sin(ang));
            }
            cono->setPolygon(forma);
            cono->setBrush(QBrush(nivel.alarmaActiva() ? QColor(255, 40, 30, 110)
                                                       : QColor(255, 210, 60, 60)));
        } else if (esBala) {
            ponerPixmap(grafico, pxBala);
            grafico->setPos(arma.getCentroX() - pxBala.width() / 2.0,
                            arma.getCentroY() - pxBala.height() / 2.0);
            grafico->setZValue(22);
        }
    }
}

void MainWindow::sincronizarHudNivel2()
{
    const Nivel &nivel = juego.getNivel();
    const PersonajePrincipal *p = nivel.getJugador();
    const EstadoNivel estado = nivel.getEstado();
    const double ancho = Nivel::COLUMNAS_MAPA * Nivel::TAMANO_CELDA;
    const double alto = Nivel::FILAS_MAPA * Nivel::TAMANO_CELDA;

    // Vidas.
    const int vidas = p ? p->getVida() : 0;
    if (vidas != vidasN2Mostradas) {
        vidasN2Mostradas = vidas;
        for (int i = 0; i < corazonesN2.size(); ++i)
            corazonesN2[i]->setOpacity(i < vidas ? 1.0 : 0.2);
    }

    // Tiempo restante.
    const int segundos = std::max(0, int(std::ceil(nivel.getTiempoRestante())));
    if (segundos != tiempoN2Mostrado) {
        tiempoN2Mostrado = segundos;
        textoTiempoN2->setPlainText(QString("Tiempo: %1 s").arg(segundos));
        centrarTexto(textoTiempoN2, ancho / 2.0, 6);
    }

    // Inventario: munición, código y hojas.
    const int balas = p ? int(p->getMunicion()) : 0;
    if (balas != balasN2Mostradas) {
        balasN2Mostradas = balas;
        textoBalasN2->setPlainText(QString("x%1").arg(balas));
        iconoBalasN2->setOpacity(balas > 0 ? 1.0 : 0.45);
    }
    const int tieneCodigo = (p && p->getTieneCodigo()) ? 1 : 0;
    if (tieneCodigo != codigoN2Mostrado) {
        codigoN2Mostrado = tieneCodigo;
        textoCodigoN2->setPlainText(QString("%1/1").arg(tieneCodigo));
        iconoCodigoN2->setOpacity(tieneCodigo ? 1.0 : 0.45);
    }
    const int hojas = p ? int(p->getHojas()) : 0;
    if (hojas != hojasN2Mostradas) {
        hojasN2Mostradas = hojas;
        textoHojasN2->setPlainText(QString("%1/%2").arg(hojas).arg(int(ObjetosEstaticos::HOJAS_NECESARIAS)));
        iconoHojasN2->setOpacity(hojas > 0 ? 1.0 : 0.45);
    }

    // Alarma de las cámaras.
    mostrar(textoAlarmaN2, estado == JUGANDO && nivel.alarmaActiva());
    const bool alerta = estado == JUGANDO && nivel.alarmaActiva();
    mostrar(alertaN2, alerta);
    if (alerta && alertaN2)
        alertaN2->setOpacity(0.5 + 0.5 * std::sin(tiempoAnimacion * 12.0));

    // Cuenta regresiva: 0 = oculta, 1..3 = número, 100 = "¡YA!".
    int cuenta = 0;
    if (estado == PREPARACION)
        cuenta = std::max(1, int(std::ceil(nivel.getTiempoPreparacion())));
    else if (estado == JUGANDO && nivel.getTiempo() < 0.8)
        cuenta = 100;
    if (cuenta != cuentaN2Mostrada) {
        cuentaN2Mostrada = cuenta;
        mostrar(textoCuentaN2, cuenta != 0);
        if (cuenta != 0) {
            textoCuentaN2->setPlainText(cuenta == 100 ? QString("¡YA!") : QString::number(cuenta));
            centrarTexto(textoCuentaN2, ancho / 2.0, alto / 2.0 - 70.0);
        }
    }

    // Resultado: 0 = jugando, 1 = completado, 2 = perdido.
    const int resultado = estado == COMPLETADO ? 1 : (estado == PERDIDO ? 2 : 0);
    if (resultado != resultadoN2Mostrado) {
        resultadoN2Mostrado = resultado;
        const bool visible = resultado != 0;
        mostrar(overlayN2, visible);
        mostrar(textoResultadoN2, visible);
        mostrar(textoMotivoN2, visible);
        mostrar(textoReiniciarN2, visible);
        if (visible) {
            if (resultado == 1) {
                textoResultadoN2->setDefaultTextColor(QColor(120, 230, 120));
                textoResultadoN2->setPlainText("¡MISIÓN COMPLETADA!");
                textoMotivoN2->setPlainText("Terminator reunió el código y las hojas y abrió la puerta.");
                textoReiniciarN2->setPlainText("Presiona R para jugar de nuevo   |   M para volver al menú");
            } else {
                textoResultadoN2->setDefaultTextColor(QColor(240, 90, 80));
                textoResultadoN2->setPlainText("¡MISIÓN FALLIDA!");
                QString motivo = "Terminator no logró escapar.";
                switch (nivel.getMotivoDerrota()) {
                case VIDAS_AGOTADAS: motivo = "Terminator se quedó sin vidas."; break;
                case TIEMPO_AGOTADO: motivo = "Se acabó el tiempo."; break;
                case CAPTURADO:      motivo = "Aureliano atrapó a Terminator."; break;
                default:             break;
                }
                textoMotivoN2->setPlainText(motivo);
                textoReiniciarN2->setPlainText("Presiona R para reintentar   |   M para volver al menú");
            }
            centrarTexto(textoResultadoN2, ancho / 2.0, alto / 2.0 - 90.0);
            centrarTexto(textoMotivoN2, ancho / 2.0, alto / 2.0 - 20.0);
            centrarTexto(textoReiniciarN2, ancho / 2.0, alto / 2.0 + 40.0);
        }
    }
}
