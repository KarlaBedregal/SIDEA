#include "GeneradorIncidentes.h"
#include "core/CentralDespacho.h"
#include "PatronDemanda.h"
#include <chrono>
#include "graph/MapaArequipa.h"
#include <algorithm>
#include <stdexcept>

GeneradorIncidentes::GeneradorIncidentes(CentralDespacho& central, int intervaloMs,
                                         int nodoMax, int limiteIncidentes, ParametrosDemanda demanda)
    : m_central(central), m_intervaloMs(intervaloMs), m_nodoMax(nodoMax),
      m_limiteIncidentes(limiteIncidentes), m_demanda(demanda),
      m_rng(demanda.semilla ? *demanda.semilla : std::random_device{}()) {
    if (intervaloMs <= 0 || nodoMax < 0 || limiteIncidentes < 0 || !demanda.esValida())
        throw std::invalid_argument("Parámetros no válidos para el generador");
    m_nodoMax = std::min(nodoMax, MapaArequipa::compartido().totalNodos() - 1);
}

GeneradorIncidentes::~GeneradorIncidentes() { detener(); }

void GeneradorIncidentes::iniciar() {
    if (m_activo) {
        if (m_pausado) reanudar();
        return;
    }
    if (m_hilo.joinable()) m_hilo.join();
    m_activo = true;
    m_pausado = false;
    m_hilo = std::thread(&GeneradorIncidentes::bucleGeneracion, this);
}

void GeneradorIncidentes::pausar() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pausado = true;
    }
    m_cv.notify_all();
}

void GeneradorIncidentes::reanudar() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pausado = false;
    }
    m_cv.notify_all();
}

void GeneradorIncidentes::detener() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_activo = false;
        m_pausado = false;
    }
    m_cv.notify_all();
    if (m_hilo.joinable()) m_hilo.join();
}

bool GeneradorIncidentes::estaActivo() const { return m_activo; }
bool GeneradorIncidentes::estaPausado() const { return m_pausado; }
int GeneradorIncidentes::totalGenerados() const { return m_contadorId.load(); }

void GeneradorIncidentes::bucleGeneracion() {
    // El generador es el reloj de la ciudad: espera un tick (intervalo / ticksPorIncidente),
    // avanza el reloj simulado en 1 y, cada ticksPorIncidente ticks, crea un incidente.
    const int ticksPorIncidente = m_demanda.ticksPorIncidente;
    const auto duracionTick = std::chrono::milliseconds(std::max(1, m_intervaloMs / ticksPorIncidente));
    int ticksDesdeUltimo = 0;
    std::unique_lock<std::mutex> lock(m_mutex);
    while (m_activo) {
        if (m_limiteIncidentes > 0 && m_contadorId.load() >= m_limiteIncidentes)
            break;
        m_cv.wait(lock, [this]() { return !m_activo || !m_pausado; });
        if (!m_activo) break;
        if (m_cv.wait_for(lock, duracionTick, [this]() { return !m_activo || m_pausado; })) {
            continue;
        }
        if (!m_activo || m_pausado) continue;
        lock.unlock();
        m_central.avanzarReloj(1);
        if (++ticksDesdeUltimo == ticksPorIncidente) {
            ticksDesdeUltimo = 0;
            // Incidente según el patrón de demanda de la hora simulada (zonas calientes por franja).
            m_central.recibirIncidente(
                PatronDemanda::generar(m_contadorId++, m_central.horaSimulada(), m_nodoMax, m_rng,
                                       m_demanda.probZonaCaliente));
        }
        lock.lock();
        if (m_limiteIncidentes > 0 && m_contadorId.load() >= m_limiteIncidentes)
            m_activo = false;
    }
    m_activo = false;
}
