#include "ConfiguracionEscenario.h"
#include "UnidadFactory.h"
#include "graph/Dijkstra.h"
#include "graph/MapaArequipa.h"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>

bool ConfiguracionEscenario::esValida() const {
    for (int n : {ambulancias, bomberos, serenazgos})
        if (n < MIN_POR_TIPO || n > MAX_POR_TIPO) return false;
    return demanda.esValida();
}

std::vector<int> basesAutomaticas(const MapaArequipa& mapa, const std::vector<int>& preferidas,
                                  int cantidad) {
    std::vector<int> bases;
    for (int nodo : preferidas)
        if (static_cast<int>(bases.size()) < cantidad) bases.push_back(nodo);
    // Distancia de cada distrito a su base más cercana (se actualiza al agregar una base).
    std::vector<double> cercania(mapa.totalNodos(), std::numeric_limits<double>::infinity());
    const auto acercar = [&](int base) {
        const auto r = dijkstra(mapa.grafo(), base);
        for (int n = 0; n < mapa.totalNodos(); ++n) cercania[n] = std::min(cercania[n], r.distanciaA(n));
    };
    for (int base : bases) acercar(base);
    while (static_cast<int>(bases.size()) < cantidad) {
        int lejano = -1;
        double mayor = -1.0;
        for (int n = 0; n < mapa.totalNodos(); ++n)
            if (cercania[n] > mayor && cercania[n] < std::numeric_limits<double>::infinity()) {
                mayor = cercania[n];
                lejano = n;
            }
        if (lejano < 0) lejano = 0;  // sin bases previas: se empieza por el Centro Histórico
        bases.push_back(lejano);
        acercar(lejano);
    }
    return bases;
}

std::vector<std::shared_ptr<Unidad>> crearFlota(const ConfiguracionEscenario& config,
                                                const MapaArequipa& mapa) {
    if (!config.esValida()) throw std::invalid_argument("Configuración de escenario no válida");
    struct Grupo { TipoUnidad tipo; const char* prefijo; int cantidad; std::vector<int> preferidas; };
    // Bases originales del proyecto: con la configuración por defecto la flota es la de siempre.
    const Grupo grupos[] = {
        {TipoUnidad::AMBULANCIA, "AMB", config.ambulancias, {0, 4, 9}},
        {TipoUnidad::BOMBERO, "BOM", config.bomberos, {1, 3}},
        {TipoUnidad::SERENAZGO, "SER", config.serenazgos, {2, 6, 8}},
    };
    std::vector<std::shared_ptr<Unidad>> flota;
    int id = 1;
    for (const auto& g : grupos) {
        const auto bases = basesAutomaticas(mapa, g.preferidas, g.cantidad);
        for (std::size_t i = 0; i < bases.size(); ++i) {
            char nombre[16];
            std::snprintf(nombre, sizeof nombre, "%s-%02d", g.prefijo, static_cast<int>(i) + 1);
            flota.push_back(UnidadFactory::crear(id++, g.tipo, nombre, bases[i]));
        }
    }
    return flota;
}
