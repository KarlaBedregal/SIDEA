#include "MainWindow.h"
#include "ui_MainWindow.h"
#include "MapaWidget.h"
#include "PanelControl.h"
#include "EstadisticasWidget.h"
#include "LogPanel.h"
#include "DialogoEscenario.h"
#include "core/CentralDespacho.h"
#include "core/Incidente.h"
#include "core/UnidadFactory.h"
#include "graph/MapaArequipa.h"
#include "patterns/IObserver.h"
#include "stats/Estadisticas.h"
#include "strategies/EstrategiaMasCercana.h"
#include "strategies/EstrategiaPrioridad.h"
#include "strategies/EstrategiaBalanceCarga.h"
#include "threading/GeneradorIncidentes.h"
#include "threading/PatronDemanda.h"
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QStandardPaths>
#include <QVBoxLayout>

class MainWindowObserver : public IObserver {
public:
    explicit MainWindowObserver(MainWindow* w) : m_window(w) {}
    void actualizar(const std::string& evento) override {
        QMetaObject::invokeMethod(m_window, "onEventoDespacho",
            Qt::QueuedConnection,
            Q_ARG(QString, QString::fromStdString(evento)));
    }
private:
    MainWindow* m_window;
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
    ui->setupUi(this);

    m_mapa = std::make_unique<MapaArequipa>();
    m_mapaWidget = new MapaWidget(*m_mapa, this);

    auto obs = std::make_shared<MainWindowObserver>(this);
    m_observer = obs;
    CentralDespacho::instancia().suscribir(obs);

    m_timerSimulacion = new QTimer(this);
    connect(m_timerSimulacion, &QTimer::timeout, this, &MainWindow::onTickSimulacion);

    configurarUI();
    inicializarEscenario();
    configurarConexiones();
    connect(m_mapaWidget, &MapaWidget::incidenteSolicitado, this, &MainWindow::onIncidenteManual);

    if (s_persistirHistorial) {
        const auto cargados = CentralDespacho::instancia().cargarHistorial(rutaHistorial().toStdString());
        if (cargados > 0 && m_logPanel)
            m_logPanel->agregarEvento(
                QStringLiteral("● Historial cargado: %1 incidentes de sesiones anteriores").arg(cargados), "info");
    }
}

QString MainWindow::rutaHistorial() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/historial.csv";
}

MainWindow::~MainWindow() {
    onDetenerSimulacion();
    if (s_persistirHistorial) {
        try {
            QDir().mkpath(QFileInfo(rutaHistorial()).absolutePath());
            CentralDespacho::instancia().guardarHistorial(rutaHistorial().toStdString());
        } catch (const std::exception&) {
            // Sin permiso de escritura: se pierde el historial de esta sesión, la app cierra igual.
        }
    }
    CentralDespacho::instancia().desuscribir(m_observer);
    delete ui;
}

void MainWindow::configurarUI() {
    setWindowTitle("SIDEA — Sistema de Despacho de Emergencias de Arequipa");
    resize(1280, 800);

    auto* mapaLayout = new QVBoxLayout(ui->mapaContainer);
    mapaLayout->setContentsMargins(0, 0, 0, 0);
    mapaLayout->addWidget(m_mapaWidget);

    m_panelControl = new PanelControl(ui->panelControlContainer);
    auto* panelLayout = new QVBoxLayout(ui->panelControlContainer);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->addWidget(m_panelControl);

    m_estadisticasWidget = new EstadisticasWidget(ui->estadisticasContainer);
    auto* statsLayout = new QVBoxLayout(ui->estadisticasContainer);
    statsLayout->setContentsMargins(0, 0, 0, 0);
    statsLayout->addWidget(m_estadisticasWidget);

    // Log panel: se agrega directamente al sidePanel (el contenedor del panel derecho)
    m_logPanel = new LogPanel(this);
    m_logPanel->setMaximumHeight(220);
    // Cada línea del log lleva la hora SIMULADA (hh:mm): 1 tick = 60 / TICKS_POR_HORA minutos.
    m_logPanel->setFuenteHora([] {
        const auto& central = CentralDespacho::instancia();
        const long minutos = central.ticksSimulados() % CentralDespacho::TICKS_POR_HORA * 60
                             / CentralDespacho::TICKS_POR_HORA;
        return QStringLiteral("%1:%2").arg(central.horaSimulada(), 2, 10, QChar('0'))
                                        .arg(minutos, 2, 10, QChar('0'));
    });
    auto* sideLayout = qobject_cast<QVBoxLayout*>(ui->sidePanel->layout());
    if (sideLayout) sideLayout->addWidget(m_logPanel);
}

void MainWindow::inicializarEscenario() {
    auto& central = CentralDespacho::instancia();
    if (central.getUnidades().empty()) {
        // Flota según la configuración (por defecto: 3 AMB, 2 BOM, 3 SER en las bases originales).
        for (auto& unidad : crearFlota(m_config, *m_mapa)) central.registrarUnidad(unidad);
    }
    central.setEstrategia(std::make_unique<EstrategiaMasCercana>(*m_mapa));
    m_mapaWidget->setUnidades(central.getUnidades());
    actualizarVista();
}

void MainWindow::configurarConexiones() {
    if (!m_panelControl) return;
    connect(m_panelControl, &PanelControl::iniciarPresionado,  this, &MainWindow::onIniciarSimulacion);
    connect(m_panelControl, &PanelControl::pausarPresionado,   this, &MainWindow::onPausarSimulacion);
    connect(m_panelControl, &PanelControl::detenerPresionado,  this, &MainWindow::onDetenerSimulacion);
    connect(m_panelControl, &PanelControl::estrategiaChanged,  this, &MainWindow::onEstrategiaChanged);
    connect(m_panelControl, &PanelControl::reubicacionChanged, this, [](bool activa) {
        CentralDespacho::instancia().setReubicacionPreventiva(activa);
    });
    connect(m_panelControl, &PanelControl::reiniciarPresionado, this, &MainWindow::reiniciarEscenario);
    connect(m_panelControl, &PanelControl::configurarPresionado, this, &MainWindow::abrirConfiguracion);
}

void MainWindow::reiniciarEscenario() {
    onDetenerSimulacion();
    CentralDespacho::instancia().reiniciar(m_config.conservarHistorial);
    if (m_panelControl) m_panelControl->reiniciarOpciones();  // la central volvió a reubicación desactivada
    m_ultimaFranja = -1;  // el reloj simulado volvió a las 06:00
    inicializarEscenario();
}

void MainWindow::abrirConfiguracion() {
    DialogoEscenario dialogo(m_config, this);
    if (dialogo.exec() == QDialog::Accepted) aplicarConfiguracion(dialogo.configuracion());
}

void MainWindow::aplicarConfiguracion(const ConfiguracionEscenario& config) {
    if (!config.esValida()) return;
    m_config = config;
    reiniciarEscenario();
    if (m_logPanel) {
        const auto& d = m_config.demanda;
        m_logPanel->agregarEvento(
            QStringLiteral("● Escenario: %1 AMB · %2 BOM · %3 SER · incidente cada %4 ticks · %5 % en zonas calientes · %6")
                .arg(m_config.ambulancias).arg(m_config.bomberos).arg(m_config.serenazgos)
                .arg(d.ticksPorIncidente).arg(qRound(d.probZonaCaliente * 100))
                .arg(d.semilla ? QStringLiteral("semilla %1").arg(*d.semilla) : QStringLiteral("semilla aleatoria")),
            "info");
    }
}

void MainWindow::onEstrategiaChanged(int index) {
    std::unique_ptr<EstrategiaDespacho> e;
    switch (index) {
        case 1:  e = std::make_unique<EstrategiaPrioridad>(); break;
        case 2:  e = std::make_unique<EstrategiaBalanceCarga>(); break;
        default: e = std::make_unique<EstrategiaMasCercana>(*m_mapa); break;
    }
    CentralDespacho::instancia().setEstrategia(std::move(e));
}

void MainWindow::onIniciarSimulacion() {
    // Símbolos ●►‖■ (en vez de emojis): existen en Arial/Segoe UI y en fuentes de Linux;
    // los emojis se veían como "□" donde no hay fuente de emojis. El color indica el tipo.
    if (m_logPanel && (!m_simulacionIniciada || m_simulacionPausada))
        m_logPanel->agregarEvento(m_simulacionPausada ? "► Simulación reanudada"
                                                      : "► Simulación iniciada", "info");
    if (!m_simulacionIniciada) {
        const int vel = m_panelControl ? m_panelControl->velocidadSimulacion() : 500;
        if (m_panelControl) onEstrategiaChanged(m_panelControl->estrategiaSeleccionada());
        CentralDespacho::instancia().setTickMs(vel);
        CentralDespacho::instancia().iniciar();
        m_generador = std::make_unique<GeneradorIncidentes>(
            CentralDespacho::instancia(), vel * m_config.demanda.ticksPorIncidente, m_mapa->totalNodos() - 1,
            0, m_config.demanda);
        m_generador->iniciar();
        m_timerSimulacion->start(vel);
        m_simulacionIniciada = true;
        m_simulacionPausada  = false;
        if (m_panelControl) m_panelControl->marcarIniciado();
    } else if (m_simulacionPausada) {
        if (m_generador) m_generador->reanudar();
        CentralDespacho::instancia().reanudar();
        const int vel = m_panelControl ? m_panelControl->velocidadSimulacion() : 500;
        m_timerSimulacion->start(vel);
        m_simulacionPausada = false;
        if (m_panelControl) m_panelControl->marcarIniciado();
    }
}

void MainWindow::onPausarSimulacion() {
    if (m_simulacionIniciada && !m_simulacionPausada) {
        if (m_generador) m_generador->pausar();
        CentralDespacho::instancia().pausar();  // congela también el movimiento de las unidades
        m_timerSimulacion->stop();
        m_simulacionPausada = true;
        if (m_panelControl) m_panelControl->marcarPausado();
        if (m_logPanel) m_logPanel->agregarEvento("‖ Simulación pausada", "info");
    }
}

void MainWindow::onDetenerSimulacion() {
    if (!m_simulacionIniciada) return;
    m_timerSimulacion->stop();
    if (m_generador) { m_generador->detener(); m_generador.reset(); }
    CentralDespacho::instancia().detener();
    m_simulacionIniciada = false;
    m_simulacionPausada  = false;
    if (m_panelControl) m_panelControl->marcarDetenido();
    if (m_mapaWidget) m_mapaWidget->actualizar();
    if (m_logPanel) m_logPanel->agregarEvento("■ Simulación detenida", "info");
}

void MainWindow::onTickSimulacion() {
    auto& central = CentralDespacho::instancia();
    if (m_mapaWidget) {
        m_mapaWidget->setUnidades(central.getUnidades());
        m_mapaWidget->setIncidentes(central.getIncidentesPendientes());
        const int hora = central.horaSimulada();  // reloj de la simulación, no del sistema
        const int inicioProxima = (PatronDemanda::franja(hora) + 1) * 6 % 24;
        m_mapaWidget->setHoraSimulada(hora, QString::fromStdString(PatronDemanda::nombreFranja(hora)),
            QStringLiteral("%1 a las %2:00")
                .arg(QString::fromStdString(PatronDemanda::nombreFranja(inicioProxima)))
                .arg(inicioProxima, 2, 10, QChar('0')));
        // Riesgo normalizado: % del riesgo total de los 20 distritos a esta hora (suman 100 %).
        auto zonas = central.zonasDeMayorRiesgo(MapaArequipa::compartido().totalNodos(), hora);
        double total = 0.0;
        for (const auto& z : zonas) total += z.probabilidad;
        if (zonas.size() > 3) zonas.resize(3);
        if (total > 0.0) for (auto& z : zonas) z.probabilidad /= total;
        m_mapaWidget->setZonasRiesgo(zonas);
        const int franja = PatronDemanda::franja(hora);
        if (m_simulacionIniciada && franja != m_ultimaFranja && m_logPanel)
            m_logPanel->agregarEvento(QStringLiteral("● %1:00 — empieza la %2")
                .arg(hora, 2, 10, QChar('0'))
                .arg(QString::fromStdString(PatronDemanda::nombreFranja(hora))), "info");
        m_ultimaFranja = franja;
        m_mapaWidget->actualizar();
    }
    actualizarVista();
}

void MainWindow::onIncidenteManual(int nodo, int tipo, int prioridad) {
    // Entra por la misma puerta que los del generador: la central lo encola, lo notifica
    // (el log lo muestra como "Nuevo: …") y lo despacha con la estrategia activa.
    // Si la simulación no está corriendo, queda pendiente en el mapa hasta que se inicie.
    CentralDespacho::instancia().recibirIncidente(std::make_shared<Incidente>(
        m_siguienteIdManual++, static_cast<TipoIncidente>(tipo), nodo,
        static_cast<PrioridadIncidente>(prioridad)));
}

void MainWindow::onEventoDespacho(QString evento) {
    if (m_mapaWidget) {
        auto& central = CentralDespacho::instancia();
        m_mapaWidget->setUnidades(central.getUnidades());
        m_mapaWidget->setIncidentes(central.getIncidentesPendientes());
        m_mapaWidget->actualizar();
    }
    actualizarVista();

    if (m_logPanel) {
        // Evento = "nombre" o "nombre|detalle" (ver CentralDespacho): el detalle es texto legible.
        const QString nombre = evento.section('|', 0, 0);
        const QString detalle = evento.section('|', 1);
        QString tipo = "info";
        QString texto = evento;
        if (nombre == "incidente_recibido") {
            tipo = "incidente";
            const int pend = CentralDespacho::instancia().totalIncidentesPendientes();
            texto = detalle.isEmpty() ? QStringLiteral("● Incidente recibido — cola: %1").arg(pend)
                                      : QStringLiteral("● Nuevo: %1 (cola %2)").arg(detalle).arg(pend);
        } else if (nombre == "unidad_asignada") {
            tipo = "asignacion";
            texto = detalle.isEmpty() ? QStringLiteral("● Unidad asignada al incidente")
                                      : QStringLiteral("● Despacho: %1").arg(detalle);
        } else if (nombre == "unidad_libre") {
            tipo = "libre";
            texto = detalle.isEmpty() ? QStringLiteral("● Unidad regresó a base — disponible")
                                      : QStringLiteral("● %1").arg(detalle);
        } else if (nombre == "incidente_atendido") {
            tipo = "atendido";
            const int atendidos = CentralDespacho::instancia().totalIncidentesAtendidos();
            texto = detalle.isEmpty() ? QStringLiteral("● Incidente atendido — total: %1").arg(atendidos)
                                      : QStringLiteral("● %1 (total %2)").arg(detalle).arg(atendidos);
        } else if (nombre == "prediccion_actualizada") {
            return;  // solo refresca la vista; no aporta al log
        }
        m_logPanel->agregarEvento(texto, tipo);
    }
}

void MainWindow::actualizarVista() {
    if (!m_estadisticasWidget) return;
    Estadisticas stats;
    auto& central = CentralDespacho::instancia();
    const int atendidos  = central.totalIncidentesAtendidos();
    const int pendientes = central.totalIncidentesPendientes();
    for (int i = 0; i < atendidos;  ++i) stats.registrarIncidenteAtendido();
    for (int i = 0; i < pendientes; ++i) stats.registrarIncidentePendiente();
    for (const auto& [tick, t] : central.respuestasConTick()) stats.registrarRespuesta(tick, t);
    for (const auto& u : central.getUnidades()) {
        if (!u) continue;
        EstadisticaUnidad eu;
        eu.nombre = u->getNombre();
        eu.tipo   = u->getTipoUnidad();
        eu.incidentesAtendidos = u->getIncidentesAtendidos();
        eu.porcentajeUso = u->getPorcentajeUso();
        eu.estado = u->getEstadoNombre();
        stats.agregarDatosUnidad(eu);
    }
    m_estadisticasWidget->actualizar(stats);
}
