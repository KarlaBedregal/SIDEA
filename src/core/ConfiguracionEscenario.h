#pragma once
#include <memory>
#include <vector>
#include "threading/PatronDemanda.h"

class MapaArequipa;
class Unidad;

// Entrada personalizable de una corrida (Fase B): flota, demanda y semilla.
// Los valores por defecto reproducen exactamente el escenario original.
struct ConfiguracionEscenario {
    static constexpr int MIN_POR_TIPO = 1;
    static constexpr int MAX_POR_TIPO = 6;

    int ambulancias = 3;
    int bomberos = 2;
    int serenazgos = 3;
    ParametrosDemanda demanda;  // ticks entre incidentes, % en zonas calientes y semilla
    bool conservarHistorial = true;  // al reiniciar, la predicción recuerda lo aprendido

    bool esValida() const;
};

// Bases de `cantidad` unidades de un tipo: primero las `preferidas` (en orden); cada base extra
// es el distrito más lejano por ruta (Dijkstra) de todas las bases ya elegidas: k-centro voraz,
// cubre primero la zona peor atendida. Desempate: id de nodo menor (resultado reproducible).
std::vector<int> basesAutomaticas(const MapaArequipa& mapa, const std::vector<int>& preferidas,
                                  int cantidad);

// Crea la flota: AMB-01…, BOM-01…, SER-01… con ids 1..N. Lanza invalid_argument si no es válida.
std::vector<std::shared_ptr<Unidad>> crearFlota(const ConfiguracionEscenario& config,
                                                const MapaArequipa& mapa);
