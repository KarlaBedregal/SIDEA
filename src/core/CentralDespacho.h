#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <condition_variable>
#include <thread>
#include "patterns/IObservable.h"
#include "prediction/HistorialIncidentes.h"
#include "prediction/ModeloPrediccion.h"

class Incidente;
class Unidad;
class EstrategiaDespacho;
class MapaArequipa;
class SimuladorThread;

struct ResumenComparacion {
    std::string estrategia;
    bool prediccion = false;
    int asignados = 0;
    int atendidos = 0;
    int llegadas = 0;
    double respuestaMediaTicks = 0.0;
};

class CentralDespacho : public IObservable {
public:
    static CentralDespacho& instancia();
    ~CentralDespacho();

    CentralDespacho(const CentralDespacho&) = delete;
    CentralDespacho& operator=(const CentralDespacho&) = delete;

    void registrarUnidad(std::shared_ptr<Unidad> unidad);
    void recibirIncidente(std::shared_ptr<Incidente> incidente);
    void setEstrategia(std::unique_ptr<EstrategiaDespacho> estrategia);
    void procesarCola();
    void iniciar();
    void detener();
    // Congela/continúa el movimiento de TODAS las unidades conservando su estado.
    void pausar();
    void reanudar();
    bool estaPausada() const;
    // Reloj simulado de la ciudad: TICKS_POR_HORA ticks = 1 hora; el día arranca a HORA_INICIAL.
    // Lo avanza el generador de incidentes, así que se detiene con la pausa. La predicción y
    // el historial usan esta hora (no la del reloj del sistema).
    static constexpr int TICKS_POR_HORA = 10;
    static constexpr int HORA_INICIAL = 6;
    void avanzarReloj(int ticks);
    int horaSimulada() const;
    long ticksSimulados() const;
    void setTickMs(int ms);
    // detalle: texto legible para el log ("AMB-02 libre en Yanahuara"); vacío = sin detalle.
    void notificarUnidadLibre(const std::string& detalle = {});
    void registrarIncidenteAtendido(const Incidente& incidente, const std::string& unidad = {});
    void setReubicacionPreventiva(bool activa);
    // Vuelve al estado inicial. conservarHistorial = true mantiene lo aprendido por la
    // predicción ("Nuevo escenario" en la app); los tests usan el reinicio completo.
    void reiniciar(bool conservarHistorial = false);
    void reubicarUnidades();

    std::vector<std::shared_ptr<Unidad>> getUnidades() const;
    std::vector<std::shared_ptr<Incidente>> getIncidentesPendientes() const;
    std::vector<std::shared_ptr<Incidente>> getIncidentesActivos() const;
    std::vector<RegistroHistorial> getHistorialIncidentes() const;
    // Persistencia del historial entre sesiones (Fase B5): mismo formato que exportarCSV.
    std::size_t cargarHistorial(const std::string& ruta);
    void guardarHistorial(const std::string& ruta) const;
    std::vector<PrediccionZona> zonasDeMayorRiesgo(int cantidad, int horaActual) const;
    std::vector<ResumenComparacion> comparacionPrediccion() const;
    // Segundos hasta la llegada de cada incidente que ya fue alcanzado por una unidad.
    std::vector<double> tiemposRespuesta() const;
    // (tick de recepción, respuesta en ticks) de cada incidente con llegada: para graficar.
    std::vector<std::pair<long, double>> respuestasConTick() const;
    int totalIncidentesPendientes() const;
    int totalIncidentesAtendidos() const;
    bool reubicacionPreventiva() const;

private:
    struct RegistroDespacho {
        std::shared_ptr<Incidente> incidente;
        std::string estrategia;
        bool prediccion = false;
    };

    CentralDespacho() = default;
    bool despacharUno();
    void bucleConsumo();
    void detenerHilos();

    std::vector<std::shared_ptr<Unidad>> m_unidades;
    std::vector<std::shared_ptr<Incidente>> m_cola;
    std::vector<RegistroDespacho> m_registros;
    HistorialIncidentes m_historial;
    std::unique_ptr<EstrategiaDespacho> m_estrategia;
    std::vector<std::unique_ptr<SimuladorThread>> m_hilos;
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_activa{false};
    std::thread m_consumidor;
    std::mutex m_cicloMutex;
    std::uint64_t m_revision = 0;
    int m_tickMs = 500;
    bool m_reubicacionPreventiva = false;
    bool m_pausada = false;
    std::atomic<long> m_ticksReloj{0};
};
