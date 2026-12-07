#include "PatronDemanda.h"
#include "core/IncidenteFactory.h"
#include <stdexcept>

namespace {
// Nodos de MapaArequipa. Cada franja usa distritos distintos para que el cambio se note.
const std::array<std::array<PatronDemanda::ZonaCaliente, 2>, 4> ZONAS = {{
    {{{7, TipoIncidente::ROBO}, {8, TipoIncidente::ROBO}}},                         // madrugada: Mariano Melgar, Jacobo Hunter
    {{{3, TipoIncidente::ACCIDENTE}, {6, TipoIncidente::ACCIDENTE}}},               // mañana (hora punta): Cerro Colorado, Paucarpata
    {{{9, TipoIncidente::URGENCIA_MEDICA}, {1, TipoIncidente::URGENCIA_MEDICA}}},   // tarde: J. L. Bustamante, Miraflores
    {{{0, TipoIncidente::ROBO}, {5, TipoIncidente::INCENDIO}}},                     // noche: Centro Histórico, Alto Selva Alegre
}};
}

int PatronDemanda::franja(int hora) { return ((hora % 24 + 24) % 24) / 6; }

std::string PatronDemanda::nombreFranja(int hora) {
    static const char* nombres[] = {"madrugada", "mañana", "tarde", "noche"};
    return nombres[franja(hora)];
}

std::array<PatronDemanda::ZonaCaliente, 2> PatronDemanda::zonasCalientes(int hora) {
    return ZONAS[franja(hora)];
}

std::shared_ptr<Incidente> PatronDemanda::generar(int id, int hora, int nodoMax, std::mt19937& rng,
                                                  double probZonaCaliente) {
    if (nodoMax < 0) throw std::invalid_argument("El nodo maximo no puede ser negativo");
    if (probZonaCaliente < 0.0 || probZonaCaliente > 1.0)
        throw std::invalid_argument("La probabilidad de zona caliente debe estar en [0, 1]");
    std::uniform_real_distribution<double> azar(0.0, 1.0);
    std::uniform_int_distribution<int> distNodo(0, nodoMax);
    std::uniform_int_distribution<int> distTipo(0, 3);
    std::uniform_int_distribution<int> distPrio(1, 4);
    std::uniform_int_distribution<int> distZona(0, 1);

    int nodo = distNodo(rng);
    auto tipo = static_cast<TipoIncidente>(distTipo(rng));
    const auto zona = zonasCalientes(hora)[distZona(rng)];
    // Si el mapa es más chico que la zona caliente, se queda el distrito al azar.
    if (azar(rng) < probZonaCaliente && zona.nodo <= nodoMax) {
        nodo = zona.nodo;
        if (azar(rng) < PROB_TIPO_TIPICO) tipo = zona.tipo;
    }
    return IncidenteFactory::crear(id, tipo, nodo, static_cast<PrioridadIncidente>(distPrio(rng)));
}
