#include "Estadisticas.h"
#include <algorithm>
#include <map>
#include <numeric>

void Estadisticas::registrarTiempoRespuesta(double ticks) {
    m_tiemposRespuesta.push_back(ticks);
}

void Estadisticas::registrarIncidenteAtendido() { m_atendidos++; }
void Estadisticas::registrarIncidentePendiente() { m_pendientes++; }

void Estadisticas::agregarDatosUnidad(EstadisticaUnidad datos) {
    m_unidades.push_back(std::move(datos));
}

void Estadisticas::reset() {
    m_tiemposRespuesta.clear();
    m_respuestasConTick.clear();
    m_unidades.clear();
    m_atendidos = 0;
    m_pendientes = 0;
}

double Estadisticas::tiempoPromedioRespuesta() const {
    if (m_tiemposRespuesta.empty()) return 0.0;
    double suma = std::accumulate(m_tiemposRespuesta.begin(), m_tiemposRespuesta.end(), 0.0);
    return suma / static_cast<double>(m_tiemposRespuesta.size());
}

int Estadisticas::totalAtendidos() const { return m_atendidos; }
int Estadisticas::totalPendientes() const { return m_pendientes; }

const std::vector<EstadisticaUnidad>& Estadisticas::datosUnidades() const {
    return m_unidades;
}

void Estadisticas::registrarRespuesta(long tickRecepcion, double ticks) {
    registrarTiempoRespuesta(ticks);
    m_respuestasConTick.emplace_back(tickRecepcion, ticks);
}

std::vector<std::pair<int, double>> Estadisticas::respuestaMediaPorHora(int ticksPorHora) const {
    std::map<int, std::pair<double, int>> porHora;  // hora → (suma, cantidad)
    if (ticksPorHora <= 0) return {};
    for (const auto& [tick, respuesta] : m_respuestasConTick) {
        auto& acumulado = porHora[static_cast<int>(std::max(0L, tick) / ticksPorHora)];
        acumulado.first += respuesta;
        ++acumulado.second;
    }
    std::vector<std::pair<int, double>> resultado;
    for (const auto& [hora, acumulado] : porHora)
        resultado.emplace_back(hora, acumulado.first / acumulado.second);
    return resultado;
}
