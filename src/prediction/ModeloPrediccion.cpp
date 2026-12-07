#include "ModeloPrediccion.h"
#include "HistorialIncidentes.h"
#include "graph/MapaArequipa.h"
#include <algorithm>

namespace {
constexpr double PESO_ZONA = 0.1;    // respaldo si la franja aún no tiene datos
constexpr double PESO_FRANJA = 0.9;  // elegido midiendo 200 semillas: ver DECISIONS.md
}

ModeloPrediccion::ModeloPrediccion(const HistorialIncidentes& historial, const MapaArequipa& mapa)
    : m_historial(historial), m_mapa(mapa) {}

double ModeloPrediccion::calcularProbabilidad(int nodo, int hora) const {
    int total = static_cast<int>(m_historial.todos().size());
    if (total == 0) return 0.0;
    const double freqZona = m_historial.frecuenciaPorZona(nodo);
    // Ventana de ±1 h: con pocos incidentes por hora, la hora exacta da conteos de 0/1 (ruido).
    double freqFranja = 0.0;
    for (int d = -1; d <= 1; ++d)
        freqFranja += m_historial.frecuenciaPorHora(nodo, ((hora + d) % 24 + 24) % 24);
    // Pesa más la franja horaria para que el riesgo siga a la hora del día. Si todo el
    // historial es de la misma hora, ambos términos coinciden y el orden es el de la zona.
    return (PESO_ZONA * freqZona + PESO_FRANJA * freqFranja) / total;
}

PrediccionZona ModeloPrediccion::zonaMasRiesgosa(int horaActual) const {
    auto top = topZonas(1, horaActual);
    if (top.empty()) return {-1, 0.0};
    return top[0];
}

std::vector<PrediccionZona> ModeloPrediccion::zonasDeMayorRiesgo(int horaActual) const {
    return topZonas(3, horaActual);
}

std::vector<PrediccionZona> ModeloPrediccion::topZonas(int n, int horaActual) const {
    std::vector<PrediccionZona> resultado;
    if (n <= 0) return resultado;
    for (int nodo : m_mapa.grafo().nodos()) {
        const double probabilidad = calcularProbabilidad(nodo, horaActual);
        if (probabilidad > 0.0) resultado.push_back({nodo, probabilidad});
    }
    std::sort(resultado.begin(), resultado.end(),
              [](const PrediccionZona& a, const PrediccionZona& b) {
                  return a.probabilidad != b.probabilidad ? a.probabilidad > b.probabilidad
                                                        : a.nodo < b.nodo;
              });
    if (n > 0 && static_cast<int>(resultado.size()) > n)
        resultado.resize(n);
    return resultado;
}

void ModeloPrediccion::actualizar() {
    // El modelo consulta el historial vigente en cada llamada a topZonas().
}
