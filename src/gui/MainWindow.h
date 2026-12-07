#pragma once
#include <QMainWindow>
#include <QTimer>
#include <memory>
#include "core/ConfiguracionEscenario.h"

class MapaWidget;
class PanelControl;
class EstadisticasWidget;
class LogPanel;
class MapaArequipa;
class IObserver;
class GeneradorIncidentes;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

    // Aplica flota/demanda/semilla y reinicia el escenario (lo usa el diálogo; público para tests).
    void aplicarConfiguracion(const ConfiguracionEscenario& config);
    const ConfiguracionEscenario& configuracion() const { return m_config; }

    // Historial persistente (B5): se carga al abrir y se guarda al cerrar en AppDataLocation.
    // Los tests y SIDEA_capturas lo desactivan para no tocar el historial real de la usuaria.
    static void setPersistenciaHistorial(bool activa) { s_persistirHistorial = activa; }
    static QString rutaHistorial();

private slots:
    void onIniciarSimulacion();
    void onPausarSimulacion();
    void onDetenerSimulacion();
    void onEstrategiaChanged(int index);
    void onTickSimulacion();
    void onEventoDespacho(QString evento);
    // Incidente creado por la usuaria con clic derecho en el mapa (Fase B1).
    void onIncidenteManual(int nodo, int tipo, int prioridad);

private:
    void configurarUI();
    void configurarConexiones();
    void inicializarEscenario();
    void actualizarVista();

    Ui::MainWindow* ui;
    std::unique_ptr<MapaArequipa> m_mapa;
    MapaWidget* m_mapaWidget = nullptr;
    PanelControl* m_panelControl = nullptr;
    EstadisticasWidget* m_estadisticasWidget = nullptr;
    LogPanel* m_logPanel = nullptr;
    std::shared_ptr<IObserver> m_observer;

    std::unique_ptr<GeneradorIncidentes> m_generador;
    // Ids de incidentes manuales: rango propio para no chocar con los del generador (0, 1, 2…).
    static constexpr int ID_MANUAL_INICIAL = 1000000;
    int m_siguienteIdManual = ID_MANUAL_INICIAL;
    ConfiguracionEscenario m_config;  // por defecto: la flota y la demanda originales
    void reiniciarEscenario();
    static inline bool s_persistirHistorial = true;
    void abrirConfiguracion();
    int m_ultimaFranja = -1;  // para avisar en el log cuando cambia la franja horaria
    QTimer* m_timerSimulacion = nullptr;
    bool m_simulacionIniciada = false;
    bool m_simulacionPausada = false;
};
