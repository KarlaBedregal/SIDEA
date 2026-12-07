// Entrada personalizable (Fase B2–B4): flota configurable, parámetros de demanda y semilla fija.
#include <gtest/gtest.h>
#include "core/CentralDespacho.h"
#include "core/ConfiguracionEscenario.h"
#include "core/Unidad.h"
#include "core/Incidente.h"
#include "prediction/HistorialIncidentes.h"
#include <cstdio>
#include <fstream>
#include "graph/Dijkstra.h"
#include "graph/MapaArequipa.h"
#include "threading/GeneradorIncidentes.h"
#include "threading/PatronDemanda.h"
#include <chrono>
#include <set>
#include <stdexcept>
#include <thread>
#include <tuple>

TEST(FlotaConfigurableTest, LaConfiguracionPorDefectoEsLaFlotaOriginal) {
    const auto flota = crearFlota(ConfiguracionEscenario{}, MapaArequipa::compartido());
    ASSERT_EQ(flota.size(), 8u);
    const std::vector<std::pair<std::string, int>> esperado = {
        {"AMB-01", 0}, {"AMB-02", 4}, {"AMB-03", 9}, {"BOM-01", 1}, {"BOM-02", 3},
        {"SER-01", 2}, {"SER-02", 6}, {"SER-03", 8}};
    for (std::size_t i = 0; i < flota.size(); ++i) {
        EXPECT_EQ(flota[i]->getId(), static_cast<int>(i) + 1);
        EXPECT_EQ(flota[i]->getNombre(), esperado[i].first);
        EXPECT_EQ(flota[i]->getNodoBase(), esperado[i].second);
    }
}

TEST(FlotaConfigurableTest, LaBaseExtraVaAlDistritoPeorCubierto) {
    const auto& mapa = MapaArequipa::compartido();
    const auto bases = basesAutomaticas(mapa, {0, 4, 9}, 4);
    ASSERT_EQ(bases.size(), 4u);
    // La 4.ª base es el distrito con mayor distancia (por ruta) a su base más cercana.
    double peor = -1.0;
    int esperado = -1;
    for (int n = 0; n < mapa.totalNodos(); ++n) {
        double cercana = 1e18;
        for (int b : {0, 4, 9}) cercana = std::min(cercana, dijkstra(mapa.grafo(), b).distanciaA(n));
        if (cercana > peor) { peor = cercana; esperado = n; }
    }
    EXPECT_EQ(bases[3], esperado);
    EXPECT_EQ(basesAutomaticas(mapa, {0, 4, 9}, 2), (std::vector<int>{0, 4}));  // menos: las primeras
    const auto seis = basesAutomaticas(mapa, {0, 4, 9}, 6);
    EXPECT_EQ(std::set<int>(seis.begin(), seis.end()).size(), 6u);  // sin bases repetidas
}

TEST(FlotaConfigurableTest, CantidadesPorTipoYValidacion) {
    ConfiguracionEscenario c;
    c.ambulancias = 5; c.bomberos = 1; c.serenazgos = 6;
    const auto flota = crearFlota(c, MapaArequipa::compartido());
    ASSERT_EQ(flota.size(), 12u);
    int amb = 0, bom = 0, ser = 0;
    for (const auto& u : flota) {
        if (u->getTipoUnidad() == "Ambulancia") ++amb;
        else if (u->getTipoUnidad() == "Bombero") ++bom;
        else ++ser;
    }
    EXPECT_EQ(amb, 5); EXPECT_EQ(bom, 1); EXPECT_EQ(ser, 6);
    EXPECT_EQ(flota.back()->getNombre(), "SER-06");
    c.bomberos = 0;
    EXPECT_FALSE(c.esValida());
    EXPECT_THROW(crearFlota(c, MapaArequipa::compartido()), std::invalid_argument);
    c.bomberos = 1; c.demanda.ticksPorIncidente = 11;
    EXPECT_FALSE(c.esValida());
    c.demanda.ticksPorIncidente = 1; c.demanda.probZonaCaliente = 1.5;
    EXPECT_FALSE(c.esValida());
}

TEST(ParametrosDemandaTest, ElPorcentajeEnZonasCalientesSeRespeta) {
    std::mt19937 rng(7);
    const auto calientes = PatronDemanda::zonasCalientes(8);
    const auto enZona = [&](double prob) {
        int n = 0;
        for (int i = 0; i < 2000; ++i) {
            const int nodo = PatronDemanda::generar(i, 8, 19, rng, prob)->getNodoUbicacion();
            n += nodo == calientes[0].nodo || nodo == calientes[1].nodo;
        }
        return n / 2000.0;
    };
    EXPECT_NEAR(enZona(1.0), 1.0, 1e-9);
    EXPECT_NEAR(enZona(0.0), 0.1, 0.03);   // al azar: 2 de 20 distritos
    EXPECT_NEAR(enZona(0.4), 0.46, 0.04);  // 0.4 + 0.6 × 0.1
    EXPECT_THROW(PatronDemanda::generar(0, 8, 19, rng, -0.1), std::invalid_argument);
}

namespace {
// Corre un generador hasta crear `n` incidentes y devuelve (tipo, nodo, prioridad) de cada uno.
std::vector<std::tuple<int, int, int>> secuencia(const ParametrosDemanda& demanda, int n) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        GeneradorIncidentes generador(central, demanda.ticksPorIncidente, 19, n, demanda);
        generador.iniciar();
        const auto limite = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (generador.estaActivo() && std::chrono::steady_clock::now() < limite)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::vector<std::tuple<int, int, int>> s;
    for (const auto& inc : central.getIncidentesPendientes())
        s.emplace_back(static_cast<int>(inc->getTipo()), inc->getNodoUbicacion(),
                       static_cast<int>(inc->getPrioridad()));
    central.reiniciar();
    return s;
}
}

TEST(ParametrosDemandaTest, LaSemillaFijaRepiteLaSecuenciaYElRitmoMueveElReloj) {
    ParametrosDemanda d;
    d.semilla = 2026;
    const auto a = secuencia(d, 12);
    const auto b = secuencia(d, 12);
    ASSERT_EQ(a.size(), 12u);
    EXPECT_EQ(a, b);  // misma semilla → mismos incidentes, en el mismo orden
    d.semilla = 7;
    EXPECT_NE(secuencia(d, 12), a);

    // Un incidente cada 5 ticks: 4 incidentes = 20 ticks = 2 h → 08:00.
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    d.ticksPorIncidente = 5;
    {
        GeneradorIncidentes generador(central, 5, 19, 4, d);
        generador.iniciar();
        const auto limite = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (generador.estaActivo() && std::chrono::steady_clock::now() < limite)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    EXPECT_EQ(central.ticksSimulados(), 20);
    EXPECT_EQ(central.horaSimulada(), 8);
    central.reiniciar();
    d.ticksPorIncidente = 0;
    EXPECT_THROW(GeneradorIncidentes(central, 5, 19, 4, d), std::invalid_argument);
}

TEST(HistorialPersistenteTest, ExportarEImportarConservaLosRegistrosEIgnoraLineasDanadas) {
    const std::string ruta = testing::TempDir() + "sidea_historial_test.csv";
    HistorialIncidentes original;
    original.registrar(9, TipoIncidente::URGENCIA_MEDICA, 14);
    original.registrar(3, TipoIncidente::ACCIDENTE, 8);
    original.registrar(9, TipoIncidente::ROBO, 14);
    original.exportarCSV(ruta);
    {
        std::ofstream extra(ruta, std::ios::app);
        extra << "basura sin comas\n"
              << "2026-12-07T10:00:00Z,abc,1,5\n"   // nodo no numérico
              << "2026-12-07T10:00:00Z,4,9,5\n"     // tipo fuera de rango
              << "2026-12-07T10:00:00Z,4,1,25\n"    // hora fuera de rango
              << "2026-12-07T10:00:00Z,5,0,22\r\n"; // válida (fin de línea de Windows)
    }
    HistorialIncidentes cargado;
    EXPECT_EQ(cargado.importarCSV(ruta), 4u);
    const auto r = cargado.todos();
    ASSERT_EQ(r.size(), 4u);
    EXPECT_EQ(r[0].nodo, 9);
    EXPECT_EQ(r[0].tipo, TipoIncidente::URGENCIA_MEDICA);
    EXPECT_EQ(r[0].hora, 14);
    EXPECT_EQ(r[3].nodo, 5);
    EXPECT_EQ(r[3].hora, 22);
    EXPECT_EQ(cargado.frecuenciaPorHora(9, 14), 2);  // las frecuencias del modelo se reconstruyen
    EXPECT_EQ(cargado.frecuenciaPorZona(3), 1);
    EXPECT_EQ(std::chrono::system_clock::to_time_t(r[3].timestamp), 1796637600);  // 2026-12-07 10:00 UTC
    std::remove(ruta.c_str());
    EXPECT_EQ(cargado.importarCSV(ruta), 0u);  // archivo inexistente: primera ejecución

    HistorialIncidentes chico(2);  // respeta la capacidad: quedan los más recientes
    original.exportarCSV(ruta);
    EXPECT_EQ(chico.importarCSV(ruta), 3u);
    ASSERT_EQ(chico.todos().size(), 2u);
    EXPECT_EQ(chico.todos()[0].nodo, 3);
    std::remove(ruta.c_str());
}

TEST(HistorialPersistenteTest, LaCentralGuardaCargaYConservaLoAprendidoAlReiniciar) {
    const std::string ruta = testing::TempDir() + "sidea_central_historial.csv";
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    central.recibirIncidente(std::make_shared<Incidente>(1, TipoIncidente::INCENDIO, 7, PrioridadIncidente::ALTA));
    central.recibirIncidente(std::make_shared<Incidente>(2, TipoIncidente::ROBO, 8, PrioridadIncidente::BAJA));
    central.reiniciar(true);  // "Nuevo escenario": conserva lo aprendido
    EXPECT_EQ(central.getHistorialIncidentes().size(), 2u);
    EXPECT_TRUE(central.getIncidentesPendientes().empty());
    central.guardarHistorial(ruta);
    central.reiniciar();       // reinicio completo: olvida
    EXPECT_TRUE(central.getHistorialIncidentes().empty());
    EXPECT_EQ(central.cargarHistorial(ruta), 2u);
    EXPECT_EQ(central.getHistorialIncidentes()[1].nodo, 8);
    central.reiniciar();
    std::remove(ruta.c_str());
}
