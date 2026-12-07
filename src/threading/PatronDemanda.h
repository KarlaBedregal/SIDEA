#pragma once
#include <array>
#include <memory>
#include <random>
#include <string>
#include "core/Incidente.h"

// Patrón de demanda de la ciudad simulada: es el "mundo" que genera los incidentes, NO lo que
// sabe la central. ModeloPrediccion nunca lo consulta: debe redescubrirlo desde el historial.
// Los distritos y tipos por franja son ilustrativos (no son estadísticas oficiales de Arequipa).
class PatronDemanda {
public:
    struct ZonaCaliente {
        int nodo;
        TipoIncidente tipo;  // tipo típico de esa zona en esa franja
    };

    static constexpr double PROB_ZONA_CALIENTE = 0.7;  // resto: distrito al azar
    static constexpr double PROB_TIPO_TIPICO = 0.7;    // resto: tipo al azar

    // Franja del día: 0 madrugada (0–5 h), 1 mañana (6–11), 2 tarde (12–17), 3 noche (18–23).
    static int franja(int hora);
    static std::string nombreFranja(int hora);
    static std::array<ZonaCaliente, 2> zonasCalientes(int hora);

    // Incidente según la hora simulada; nodo en [0, nodoMax]. rng inyectable para tests.
    static std::shared_ptr<Incidente> generar(int id, int hora, int nodoMax, std::mt19937& rng);
};
