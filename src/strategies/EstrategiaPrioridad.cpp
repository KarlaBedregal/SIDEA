#include "EstrategiaPrioridad.h"
#include "core/Unidad.h"
#include "core/Incidente.h"
#include "graph/Dijkstra.h"
#include <limits>

EstrategiaPrioridad::EstrategiaPrioridad(const MapaArequipa& mapa) : m_mapa(mapa) {}

std::shared_ptr<Unidad> EstrategiaPrioridad::seleccionar(
    const std::vector<std::shared_ptr<Unidad>>& unidades,
    const Incidente& incidente)
{
    // Las vías son bidireccionales: un solo Dijkstra desde el incidente da la distancia
    // de todas las unidades (en vez de uno por unidad).
    const auto distancias = dijkstra(m_mapa.grafo(), incidente.getNodoUbicacion());
    const bool urgente = incidente.getPrioridad() >= PrioridadIncidente::ALTA;

    std::shared_ptr<Unidad> elegida;
    int menorCarga = std::numeric_limits<int>::max();
    double menorDist = std::numeric_limits<double>::infinity();
    for (const auto& unidad : unidades) {
        if (!unidad || !unidad->estaLibre()) continue;
        const double dist = distancias.distanciaA(unidad->getNodoActual());
        if (!distancias.alcanzable(unidad->getNodoActual())) continue;
        const int carga = urgente ? 0 : unidad->getIncidentesAtendidos();
        if (carga < menorCarga || (carga == menorCarga && dist < menorDist)) {
            elegida = unidad;
            menorCarga = carga;
            menorDist = dist;
        }
    }
    return elegida;
}
