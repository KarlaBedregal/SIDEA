#include "CentralDespacho.h"
#include "Incidente.h"
#include "Unidad.h"
#include "strategies/EstrategiaDespacho.h"
#include "graph/MapaArequipa.h"
#include "threading/SimuladorThread.h"
#include "prediction/ModeloPrediccion.h"
#include "graph/Dijkstra.h"
#include <algorithm>
#include <chrono>
#include <iterator>
#include <map>
#include <stdexcept>

namespace {
// Los eventos del Observer son "nombre" o "nombre|detalle": el nombre identifica el evento y
// el detalle es texto legible para el log (unidad, zona, tipo y prioridad).
std::string conDetalle(const char* evento, const std::string& detalle) {
    return std::string(evento) + '|' + detalle;
}

// "José Luis Bustamante — Urgencia médica, Crítica": la zona primero (es lo que se busca en el mapa).
std::string describir(const Incidente& inc) {
    return MapaArequipa::compartido().nombreZona(inc.getNodoUbicacion()) + " — " +
           inc.tipoToString() + ", " + inc.prioridadToString();
}
// Zonas de mayor riesgo que cubre la reubicación preventiva (máx. 1 unidad por tipo en cada una).
constexpr int ZONAS_REUBICACION = 2;

}

CentralDespacho::~CentralDespacho() { detener(); }

// Patrón Singleton (Meyers' Singleton):
// La instancia estática local se inicializa de forma lazy y thread-safe (garantizado desde C++11)
// en la primera llamada y se retorna siempre la misma y única referencia en todo el sistema.
CentralDespacho& CentralDespacho::instancia() {
    static CentralDespacho instance;
    return instance;
}

void CentralDespacho::registrarUnidad(std::shared_ptr<Unidad> unidad) {
    if (!unidad) throw std::invalid_argument("La unidad no puede ser nula");
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (const auto& registrada : m_unidades) {
            if (registrada == unidad || registrada->getId() == unidad->getId())
                throw std::invalid_argument("La unidad ya está registrada");
        }
        if (m_activa) {
            auto sim = std::make_unique<SimuladorThread>(unidad, m_tickMs);
            sim->iniciar();
            if (m_pausada) sim->pausar();  // una unidad nueva respeta la pausa vigente
            m_hilos.push_back(std::move(sim));
        }
        m_unidades.push_back(std::move(unidad));
        ++m_revision;
    }
    m_cv.notify_one();
}

void CentralDespacho::recibirIncidente(std::shared_ptr<Incidente> incidente) {
    const auto& mapa = MapaArequipa::compartido();
    if (!incidente || !mapa.grafo().existeNodo(incidente->getNodoUbicacion()) ||
        static_cast<int>(incidente->getPrioridad()) < 1 ||
        static_cast<int>(incidente->getPrioridad()) > 4 ||
        static_cast<int>(incidente->getTipo()) < 0 ||
        static_cast<int>(incidente->getTipo()) > 3)
        throw std::invalid_argument("Incidente no válido para el mapa");
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (incidente->estaAtendido() || std::any_of(m_registros.begin(), m_registros.end(),
            [&](const auto& r) { return r.incidente->getId() == incidente->getId(); }))
            throw std::invalid_argument("Incidente atendido o identificador duplicado");
        incidente->marcarRecepcion(m_ticksReloj.load());
        m_historial.registrar(incidente->getNodoUbicacion(), incidente->getTipo(), horaSimulada());
        m_registros.push_back({incidente, {}, false});
        m_cola.push_back(incidente);
        ++m_revision;
    }
    m_cv.notify_one();
    notificar(conDetalle("incidente_recibido", describir(*incidente)));
    reubicarUnidades();
}

void CentralDespacho::setEstrategia(std::unique_ptr<EstrategiaDespacho> estrategia) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_estrategia = std::move(estrategia);
        ++m_revision;
    }
    m_cv.notify_one();
}

void CentralDespacho::procesarCola() {
    despacharUno();
}

bool CentralDespacho::despacharUno() {
    std::shared_ptr<Unidad> unidadAsignada;
    std::shared_ptr<Incidente> incidenteAsignado;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        // Mantener FIFO para prioridades iguales. Un caso sin recurso compatible
        // espera en la cola sin impedir atender casos que sí tengan recurso.
        auto ordenados = m_cola;
        std::stable_sort(ordenados.begin(), ordenados.end(),
            [](const auto& a, const auto& b) {
                return static_cast<int>(a->getPrioridad()) > static_cast<int>(b->getPrioridad());
            });
        for (const auto& incidente : ordenados) {
            std::vector<std::shared_ptr<Unidad>> disponibles;
            for (const auto& unidad : m_unidades) {
                if (unidad->estaLibre() && unidad->puedeAtender(*incidente))
                    disponibles.push_back(unidad);
            }
            if (disponibles.empty()) continue;
            auto unidad = m_estrategia ? m_estrategia->seleccionar(disponibles, *incidente)
                                      : disponibles.front();
            if (!unidad || std::find(disponibles.begin(), disponibles.end(), unidad) == disponibles.end())
                continue;
            if (!unidad->asignarIncidente(incidente)) continue;
            for (auto& registro : m_registros) {
                if (registro.incidente == incidente) {
                    registro.estrategia = m_estrategia ? m_estrategia->nombre() : "Sin estrategia";
                    registro.prediccion = m_reubicacionPreventiva;
                    break;
                }
            }
            m_cola.erase(std::find(m_cola.begin(), m_cola.end(), incidente));
            unidadAsignada = std::move(unidad);
            incidenteAsignado = incidente;
            break;
        }
    }
    // Notificar fuera del lock para no bloquear a los observadores
    if (unidadAsignada)
        notificar(conDetalle("unidad_asignada",
            unidadAsignada->getNombre() + " → " + describir(*incidenteAsignado)));
    return static_cast<bool>(unidadAsignada);
}

void CentralDespacho::bucleConsumo() {
    std::unique_lock<std::mutex> lock(m_mutex);
    std::uint64_t revisionProcesada = 0;
    while (m_activa) {
        m_cv.wait(lock, [&] {
            return !m_activa || (!m_cola.empty() && m_revision != revisionProcesada);
        });
        if (!m_activa) break;
        const auto revision = m_revision;
        lock.unlock();
        while (m_activa && despacharUno()) {}
        lock.lock();
        // Si llegó otro evento durante el despacho, se procesará antes de esperar.
        revisionProcesada = revision;
    }
}

void CentralDespacho::iniciar() {
    std::lock_guard<std::mutex> ciclo(m_cicloMutex);
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_activa) return;
    m_activa = true;
    m_pausada = false;

    for (const auto& u : m_unidades) {
        auto sim = std::make_unique<SimuladorThread>(u, m_tickMs);
        sim->iniciar();
        m_hilos.push_back(std::move(sim));
    }
    m_consumidor = std::thread(&CentralDespacho::bucleConsumo, this);
}

void CentralDespacho::detener() {
    std::lock_guard<std::mutex> ciclo(m_cicloMutex);
    detenerHilos();
}

// La central es dueña de los hilos de simulación: ella los pausa, no la GUI.
// SimuladorThread suelta su propio mutex durante tick(), así que tomar el de la
// central y luego el del hilo no puede bloquearse contra un tick en curso.
void CentralDespacho::pausar() {
    std::lock_guard<std::mutex> ciclo(m_cicloMutex);
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_activa || m_pausada) return;
    m_pausada = true;
    for (auto& hilo : m_hilos) hilo->pausar();
}

void CentralDespacho::reanudar() {
    std::lock_guard<std::mutex> ciclo(m_cicloMutex);
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_pausada) return;
    m_pausada = false;
    for (auto& hilo : m_hilos) hilo->reanudar();
}

bool CentralDespacho::estaPausada() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_pausada;
}

void CentralDespacho::detenerHilos() {
    std::vector<std::unique_ptr<SimuladorThread>> hilos;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_activa = false;
        m_pausada = false;
        hilos.swap(m_hilos);
    }
    m_cv.notify_all();
    if (m_consumidor.joinable()) m_consumidor.join();
    for (auto& h : hilos) {
        if (h) h->detener();
    }
}

void CentralDespacho::setTickMs(int ms) {
    if (ms <= 0) throw std::invalid_argument("El tick debe ser positivo");
    std::lock_guard<std::mutex> lock(m_mutex);
    m_tickMs = ms;
}

// Llamado por EstadoRegresando::manejar() cuando la unidad llega a su nodo base (#7)
void CentralDespacho::notificarUnidadLibre(const std::string& detalle) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        ++m_revision;
    }
    m_cv.notify_one();
    notificar(detalle.empty() ? std::string("unidad_libre") : conDetalle("unidad_libre", detalle));
    reubicarUnidades();
}

std::vector<std::shared_ptr<Incidente>> CentralDespacho::getIncidentesActivos() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::shared_ptr<Incidente>> resultado;
    for (const auto& r : m_registros)
        if (!r.incidente->estaAtendido()) resultado.push_back(r.incidente);
    return resultado;
}

void CentralDespacho::setReubicacionPreventiva(bool activa) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_reubicacionPreventiva = activa;
        if (!activa)
            for (const auto& unidad : m_unidades) unidad->cancelarReubicacion();
    }
    if (activa) reubicarUnidades();
    notificar("prediccion_actualizada");
}

bool CentralDespacho::reubicacionPreventiva() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_reubicacionPreventiva;
}

// Reubicación preventiva greedy: para cada una de las ZONAS_REUBICACION zonas de mayor
// riesgo se envía, como máximo, la unidad libre MÁS CERCANA de cada tipo. Así se cubren
// las zonas calientes sin vaciar la ciudad; las libres no elegidas vuelven a su base.
void CentralDespacho::reubicarUnidades() {
    const auto& mapa = MapaArequipa::compartido();
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_reubicacionPreventiva) return;
    const auto zonas = ModeloPrediccion(m_historial, mapa).topZonas(ZONAS_REUBICACION, horaSimulada());
    if (zonas.empty()) return;

    std::vector<std::shared_ptr<Unidad>> candidatas;
    for (const auto& unidad : m_unidades) {
        if (!unidad->estaLibre()) continue;
        // El despacho compatible siempre tiene precedencia sobre la prevención.
        const bool pendiente = std::any_of(m_cola.begin(), m_cola.end(),
            [&](const auto& inc) { return unidad->puedeAtender(*inc); });
        if (!pendiente) candidatas.push_back(unidad);
    }

    std::vector<std::shared_ptr<Unidad>> elegidas;
    for (const auto& zona : zonas) {
        // Grafo bidireccional: un Dijkstra desde la zona da la distancia de cada unidad a ella.
        const auto desdeZona = dijkstra(mapa.grafo(), zona.nodo);
        std::map<std::string, std::pair<double, std::shared_ptr<Unidad>>> masCercanaPorTipo;
        for (const auto& unidad : candidatas) {
            if (std::find(elegidas.begin(), elegidas.end(), unidad) != elegidas.end()) continue;
            const int nodo = unidad->getNodoActual();
            if (!desdeZona.alcanzable(nodo)) continue;
            const double distancia = desdeZona.distanciaA(nodo);
            auto& mejor = masCercanaPorTipo[unidad->getTipoUnidad()];
            if (!mejor.second || distancia < mejor.first) mejor = {distancia, unidad};
        }
        for (const auto& [tipo, mejor] : masCercanaPorTipo) {
            elegidas.push_back(mejor.second);
            mejor.second->reubicar(zona.nodo);
        }
    }
    // reubicar(base) en una unidad que ya está en su base solo cancela cualquier recorrido.
    for (const auto& unidad : candidatas)
        if (std::find(elegidas.begin(), elegidas.end(), unidad) == elegidas.end())
            unidad->reubicar(unidad->getNodoBase());
}

std::vector<ResumenComparacion> CentralDespacho::comparacionPrediccion() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<ResumenComparacion> resultado;
    for (const auto& registro : m_registros) {
        if (registro.estrategia.empty()) continue;
        auto it = std::find_if(resultado.begin(), resultado.end(), [&](const auto& resumen) {
            return resumen.estrategia == registro.estrategia && resumen.prediccion == registro.prediccion;
        });
        if (it == resultado.end()) {
            resultado.push_back({registro.estrategia, registro.prediccion});
            it = std::prev(resultado.end());
        }
        ++it->asignados;
        if (registro.incidente->estaAtendido()) ++it->atendidos;
        const double respuesta = registro.incidente->tiempoRespuesta();
        if (respuesta >= 0.0) {
            it->respuestaMediaTicks += respuesta;
            ++it->llegadas;
        }
    }
    for (auto& resumen : resultado)
        if (resumen.llegadas) resumen.respuestaMediaTicks /= resumen.llegadas;
    return resultado;
}

std::vector<std::pair<long, double>> CentralDespacho::respuestasConTick() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::pair<long, double>> resultado;
    for (const auto& registro : m_registros) {
        const double t = registro.incidente->tiempoRespuesta();
        if (t >= 0.0) resultado.emplace_back(registro.incidente->tickRecepcion(), t);
    }
    return resultado;
}

std::vector<double> CentralDespacho::tiemposRespuesta() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<double> tiempos;
    for (const auto& registro : m_registros) {
        const double t = registro.incidente->tiempoRespuesta();
        if (t >= 0.0) tiempos.push_back(t);  // -1 = la unidad aún no llega
    }
    return tiempos;
}

std::vector<std::shared_ptr<Unidad>> CentralDespacho::getUnidades() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_unidades;
}

std::vector<std::shared_ptr<Incidente>> CentralDespacho::getIncidentesPendientes() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_cola;
}

void CentralDespacho::registrarIncidenteAtendido(const Incidente& incidente, const std::string& unidad) {
    // El historial ya registró el incidente al recibirlo (recibirIncidente): la predicción
    // mide dónde OCURREN las emergencias. Registrarlo otra vez aquí lo contaría doble.
    notificar(conDetalle("incidente_atendido",
        (unidad.empty() ? std::string() : unidad + " atendió ") + describir(incidente)));
}

std::size_t CentralDespacho::cargarHistorial(const std::string& ruta) {
    const auto cargados = m_historial.importarCSV(ruta);
    if (cargados > 0) notificar("prediccion_actualizada");
    return cargados;
}

void CentralDespacho::guardarHistorial(const std::string& ruta) const { m_historial.exportarCSV(ruta); }

std::vector<RegistroHistorial> CentralDespacho::getHistorialIncidentes() const {
    return m_historial.todos();
}

std::vector<PrediccionZona> CentralDespacho::zonasDeMayorRiesgo(int cantidad, int horaActual) const {
    const auto& mapa = MapaArequipa::compartido();
    const ModeloPrediccion modelo(m_historial, mapa);
    return modelo.topZonas(cantidad, horaActual);
}

int CentralDespacho::totalIncidentesPendientes() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return static_cast<int>(m_cola.size());
}

void CentralDespacho::reiniciar(bool conservarHistorial) {
    std::lock_guard<std::mutex> ciclo(m_cicloMutex);
    detenerHilos();
    std::lock_guard<std::mutex> lock(m_mutex);
    m_unidades.clear();
    m_cola.clear();
    if (!conservarHistorial) m_historial.limpiar();
    m_estrategia.reset();
    m_registros.clear();
    m_reubicacionPreventiva = false;
    m_ticksReloj = 0;
    ++m_revision;
}

void CentralDespacho::avanzarReloj(int ticks) {
    if (ticks > 0) m_ticksReloj += ticks;
}

long CentralDespacho::ticksSimulados() const { return m_ticksReloj.load(); }

int CentralDespacho::horaSimulada() const {
    return static_cast<int>((HORA_INICIAL + m_ticksReloj.load() / TICKS_POR_HORA) % 24);
}

int CentralDespacho::totalIncidentesAtendidos() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    int atendidos = 0;
    for (const auto& unidad : m_unidades) atendidos += unidad->getIncidentesAtendidos();
    return atendidos;
}
