// Reproduce los mismos 24 incidentes para las seis combinaciones, sin aleatoriedad.
// Cada iteración representa un tick; no depende de la velocidad de esta PC.
#include "core/CentralDespacho.h"
#include "core/UnidadFactory.h"
#include "core/Incidente.h"
#include "graph/MapaArequipa.h"
#include "strategies/EstrategiaMasCercana.h"
#include "strategies/EstrategiaPrioridad.h"
#include "strategies/EstrategiaBalanceCarga.h"
#include "threading/PatronDemanda.h"
#include <cstring>
#include <iomanip>
#include <iostream>

namespace {
void registrarFlota(CentralDespacho& central) {
    const int bases[] = {0, 4, 9, 1, 3, 2, 6, 8};
    for (int i = 0; i < 8; ++i) {
        const TipoUnidad tipo = i < 3 ? TipoUnidad::AMBULANCIA
                                   : i < 5 ? TipoUnidad::BOMBERO : TipoUnidad::SERENAZGO;
        central.registrarUnidad(UnidadFactory::crear(i + 1, tipo, "U" + std::to_string(i + 1), bases[i]));
    }
}

std::unique_ptr<EstrategiaDespacho> crearEstrategia(int i, std::string& nombre, const MapaArequipa& mapa) {
    if (i == 0) { nombre = "Mas cercana"; return std::make_unique<EstrategiaMasCercana>(mapa); }
    if (i == 1) { nombre = "Prioridad"; return std::make_unique<EstrategiaPrioridad>(); }
    nombre = "Balance de carga";
    return std::make_unique<EstrategiaBalanceCarga>();
}

// Escenario por franjas: 3 días simulados con el MISMO patrón de demanda que la app
// (PatronDemanda) y el reloj simulado avanzando 1 tick por paso. Devuelve la respuesta media
// (ticks) de días 2–3, cuando el modelo ya aprendió; -1 si algún incidente quedó sin llegada.
double simularFranjas(int estrategia, bool prediccion, unsigned semilla, const MapaArequipa& mapa) {
    constexpr int TICKS_DIA = 24 * CentralDespacho::TICKS_POR_HORA;
    constexpr int TICKS_GENERACION = 3 * TICKS_DIA;
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    registrarFlota(central);
    std::string nombre;
    central.setEstrategia(crearEstrategia(estrategia, nombre, mapa));
    central.setReubicacionPreventiva(prediccion);
    std::mt19937 rng(semilla);  // con/sin predicción ven la misma secuencia de incidentes
    struct Caso { std::shared_ptr<Incidente> incidente; int creado; };
    std::vector<Caso> casos;
    for (int tick = 0; tick < 4 * TICKS_GENERACION; ++tick) {
        central.avanzarReloj(1);
        if (tick < TICKS_GENERACION && tick % 3 == 2) {
            auto inc = PatronDemanda::generar(static_cast<int>(casos.size()), central.horaSimulada(), 19, rng);
            casos.push_back({inc, tick});
            central.recibirIncidente(inc);
        }
        for (int i = 0; i < 8; ++i) central.procesarCola();
        central.reubicarUnidades();
        for (const auto& unidad : central.getUnidades()) unidad->tick();
        if (tick >= TICKS_GENERACION && central.totalIncidentesPendientes() == 0 &&
            central.totalIncidentesAtendidos() == static_cast<int>(casos.size())) break;
    }
    double suma = 0;
    int llegadas = 0;
    for (const auto& caso : casos) {
        const double r = caso.incidente->tiempoRespuesta();
        if (r < 0) return -1;
        if (caso.creado >= TICKS_DIA) { suma += r; ++llegadas; }
    }
    return suma / llegadas;
}

// Promedia SEMILLAS escenarios distintos: con una sola semilla el ruido puede invertir el
// resultado (con 2026, por ejemplo, la predicción parecía empeorar "Más cercana").
int compararFranjas(const MapaArequipa& mapa) {
    constexpr unsigned SEMILLAS = 20;
    std::cout << "estrategia,semillas,respuesta_sin_prediccion,respuesta_con_prediccion,"
                 "diferencia,mejora_en_semillas\n";
    for (int estrategia = 0; estrategia < 3; ++estrategia) {
        std::string nombre;
        crearEstrategia(estrategia, nombre, mapa);
        double sumaSin = 0, sumaCon = 0;
        int mejoras = 0;
        for (unsigned semilla = 1; semilla <= SEMILLAS; ++semilla) {
            const double sin = simularFranjas(estrategia, false, semilla, mapa);
            const double con = simularFranjas(estrategia, true, semilla, mapa);
            if (sin < 0 || con < 0) return 1;
            sumaSin += sin;
            sumaCon += con;
            mejoras += con < sin;
        }
        std::cout << nombre << ',' << SEMILLAS << ',' << std::fixed << std::setprecision(3)
                  << sumaSin / SEMILLAS << ',' << sumaCon / SEMILLAS << ','
                  << (sumaCon - sumaSin) / SEMILLAS << ',' << mejoras << '\n';
    }
    CentralDespacho::instancia().reiniciar();
    return 0;
}
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--franjas") == 0) {
        MapaArequipa mapa;
        return compararFranjas(mapa);
    }
    MapaArequipa mapa;
    auto& central = CentralDespacho::instancia();
    std::cout << "estrategia,prediccion,incidentes,llegadas,respuesta_media_ticks,atendidos,fin_tick\n";
    for (int estrategia = 0; estrategia < 3; ++estrategia) {
        for (bool prediccion : {false, true}) {
            central.reiniciar();
            for (int i = 0; i < 8; ++i) {
                const TipoUnidad tipo = i < 3 ? TipoUnidad::AMBULANCIA
                                           : i < 5 ? TipoUnidad::BOMBERO : TipoUnidad::SERENAZGO;
                const int bases[] = {0, 4, 9, 1, 3, 2, 6, 8};
                central.registrarUnidad(UnidadFactory::crear(i + 1, tipo, "U" + std::to_string(i + 1), bases[i]));
            }
            std::string nombre;
            if (estrategia == 0) {
                central.setEstrategia(std::make_unique<EstrategiaMasCercana>(mapa));
                nombre = "Mas cercana";
            } else if (estrategia == 1) {
                central.setEstrategia(std::make_unique<EstrategiaPrioridad>());
                nombre = "Prioridad";
            } else {
                central.setEstrategia(std::make_unique<EstrategiaBalanceCarga>());
                nombre = "Balance de carga";
            }
            central.setReubicacionPreventiva(prediccion);
            struct Caso { std::shared_ptr<Incidente> incidente; int creado; bool llego = false; };
            std::vector<Caso> casos;
            int sumaTicks = 0, llegadas = 0, tick = 0;
            for (; tick < 1000; ++tick) {
                if (tick % 12 == 0 && casos.size() < 24) {
                    const int id = static_cast<int>(casos.size());
                    const int nodo = id % 4 == 0 ? 10 : 3;
                    auto inc = std::make_shared<Incidente>(id, static_cast<TipoIncidente>(id % 4),
                        nodo, static_cast<PrioridadIncidente>(1 + id % 4));
                    casos.push_back({inc, tick});
                    central.recibirIncidente(inc);
                }
                for (int i = 0; i < 8; ++i) central.procesarCola();
                central.reubicarUnidades();
                for (const auto& unidad : central.getUnidades()) unidad->tick();
                for (auto& caso : casos) {
                    if (!caso.llego && caso.incidente->tiempoRespuesta() >= 0) {
                        caso.llego = true;
                        ++llegadas;
                        sumaTicks += tick - caso.creado + 1;
                    }
                }
                bool libres = true;
                for (const auto& unidad : central.getUnidades()) libres &= unidad->estaLibre();
                if (casos.size() == 24 && central.totalIncidentesAtendidos() == 24 && libres) break;
            }
            if (llegadas != 24 || central.totalIncidentesAtendidos() != 24) return 1;
            std::cout << nombre << ',' << (prediccion ? "si" : "no") << ",24," << llegadas << ','
                      << std::fixed << std::setprecision(3) << static_cast<double>(sumaTicks) / llegadas
                      << ',' << central.totalIncidentesAtendidos() << ',' << tick << '\n';
        }
    }
    central.reiniciar();
}
