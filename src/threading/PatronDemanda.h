#pragma once
#include <array>
#include <cstdint>
#include <optional>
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
    // probZonaCaliente: fracción de incidentes que cae en las zonas calientes (B3; por defecto 0.7).
    static std::shared_ptr<Incidente> generar(int id, int hora, int nodoMax, std::mt19937& rng,
                                              double probZonaCaliente = PROB_ZONA_CALIENTE);
};

// Parámetros de demanda que la usuaria puede cambiar (Fase B3–B4).
struct ParametrosDemanda {
    int ticksPorIncidente = 3;  // un incidente nuevo cada N ticks (1 = muy cargado, 10 = tranquilo)
    double probZonaCaliente = PatronDemanda::PROB_ZONA_CALIENTE;  // 0 = todo al azar, 1 = solo zonas calientes
    std::optional<std::uint32_t> semilla;  // con valor: misma secuencia de incidentes en cada corrida

    bool esValida() const {
        return ticksPorIncidente >= 1 && ticksPorIncidente <= 10 && probZonaCaliente >= 0.0 &&
               probZonaCaliente <= 1.0;
    }
};
