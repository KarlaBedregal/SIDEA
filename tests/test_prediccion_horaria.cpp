// Reloj simulado, patrón de demanda por franja y predicción que lo redescubre desde el historial.
#include <gtest/gtest.h>
#include "core/Ambulancia.h"
#include "core/CentralDespacho.h"
#include "core/Incidente.h"
#include "graph/MapaArequipa.h"
#include "prediction/HistorialIncidentes.h"
#include "prediction/ModeloPrediccion.h"
#include "threading/GeneradorIncidentes.h"
#include "threading/PatronDemanda.h"
#include <chrono>
#include <set>
#include <thread>

TEST(RelojSimuladoTest, AvanzaUnaHoraCadaDiezTicksDaLaVueltaYSeReinicia) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    EXPECT_EQ(central.horaSimulada(), CentralDespacho::HORA_INICIAL);
    central.avanzarReloj(CentralDespacho::TICKS_POR_HORA - 1);
    EXPECT_EQ(central.horaSimulada(), 6);  // 9 ticks todavía no completan la hora
    central.avanzarReloj(1);
    EXPECT_EQ(central.horaSimulada(), 7);
    central.avanzarReloj(-50);              // los ticks negativos se ignoran
    EXPECT_EQ(central.horaSimulada(), 7);
    central.avanzarReloj(17 * CentralDespacho::TICKS_POR_HORA);
    EXPECT_EQ(central.horaSimulada(), 0);   // 7 + 17 = 24 → medianoche
    central.reiniciar();
    EXPECT_EQ(central.horaSimulada(), 6);
}

TEST(RelojSimuladoTest, ElHistorialGuardaLaHoraSimuladaNoLaDelSistema) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    central.avanzarReloj(15 * CentralDespacho::TICKS_POR_HORA);  // 06:00 + 15 h = 21:00
    central.recibirIncidente(std::make_shared<Incidente>(1, TipoIncidente::ROBO, 0,
                                                         PrioridadIncidente::ALTA));
    ASSERT_EQ(central.getHistorialIncidentes().size(), 1u);
    EXPECT_EQ(central.getHistorialIncidentes().front().hora, 21);
    central.reiniciar();
}

TEST(RelojSimuladoTest, ElGeneradorAvanzaElRelojTresTicksPorIncidente) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        GeneradorIncidentes generador(central, 1, 19, 10);  // 10 incidentes, 1 ms entre cada uno
        generador.iniciar();
        const auto limite = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (generador.estaActivo() && std::chrono::steady_clock::now() < limite)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        ASSERT_EQ(generador.totalGenerados(), 10);
    }
    // 10 × 3 ticks = 30 ticks = 3 h → 06:00 + 3 h = 09:00
    EXPECT_EQ(central.horaSimulada(), 9);
    for (const auto& r : central.getHistorialIncidentes()) {
        EXPECT_GE(r.hora, 6);
        EXPECT_LE(r.hora, 9);
    }
    central.reiniciar();
}

TEST(RelojSimuladoTest, ElTiempoDeRespuestaSeMideEnTicksYLaPausaNoCuenta) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    auto amb = std::make_shared<Ambulancia>(1, "AMB", 10);  // Sachaca → Centro: varios tramos
    central.registrarUnidad(amb);
    central.avanzarReloj(40);  // el reloj no empieza en 0: se mide la diferencia
    auto inc = std::make_shared<Incidente>(1, TipoIncidente::URGENCIA_MEDICA, 0, PrioridadIncidente::ALTA);
    central.recibirIncidente(inc);
    central.procesarCola();
    // "Pausa": pasa tiempo real sin ticks; no debe sumar nada.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    int ticks = 0;
    while (inc->tiempoRespuesta() < 0 && ticks < 100) {
        central.avanzarReloj(1);
        amb->tick();
        ++ticks;
    }
    ASSERT_GE(inc->tiempoRespuesta(), 0.0);
    EXPECT_DOUBLE_EQ(inc->tiempoRespuesta(), ticks);
    central.reiniciar();
}

TEST(PatronDemandaTest, FranjasDelDia) {
    EXPECT_EQ(PatronDemanda::franja(0), 0);
    EXPECT_EQ(PatronDemanda::franja(5), 0);
    EXPECT_EQ(PatronDemanda::franja(6), 1);
    EXPECT_EQ(PatronDemanda::franja(12), 2);
    EXPECT_EQ(PatronDemanda::franja(23), 3);
    EXPECT_EQ(PatronDemanda::franja(24), 0);
    EXPECT_EQ(PatronDemanda::nombreFranja(8), "mañana");
    EXPECT_EQ(PatronDemanda::nombreFranja(20), "noche");
}

TEST(PatronDemandaTest, LaMayoriaCaeEnLasZonasCalientesDeLaFranja) {
    std::mt19937 rng(42);
    const auto calientes = PatronDemanda::zonasCalientes(8);  // mañana: Cerro Colorado, Paucarpata
    int enCalientes = 0, tipoTipico = 0;
    const int total = 2000;
    for (int i = 0; i < total; ++i) {
        const auto inc = PatronDemanda::generar(i, 8, 19, rng);
        ASSERT_GE(inc->getNodoUbicacion(), 0);
        ASSERT_LE(inc->getNodoUbicacion(), 19);
        if (inc->getNodoUbicacion() == calientes[0].nodo || inc->getNodoUbicacion() == calientes[1].nodo) {
            ++enCalientes;
            if (inc->getTipo() == TipoIncidente::ACCIDENTE) ++tipoTipico;
        }
    }
    // Esperado ≈ 0.7 + 0.3 × 2/20 = 73 %; el resto sigue repartido al azar.
    EXPECT_GT(enCalientes, total * 0.65);
    EXPECT_LT(enCalientes, total * 0.80);
    EXPECT_GT(tipoTipico, enCalientes / 2);
}

TEST(PatronDemandaTest, RespetaUnMapaMasChicoQueLasZonasCalientes) {
    std::mt19937 rng(7);
    for (int i = 0; i < 200; ++i)
        EXPECT_LE(PatronDemanda::generar(i, 8, 2, rng)->getNodoUbicacion(), 2);  // 3 y 6 no existen
    EXPECT_THROW(PatronDemanda::generar(0, 8, -1, rng), std::invalid_argument);
}

// El modelo nunca ve PatronDemanda: solo el historial. Tras tres días simulados debe
// anticipar las dos zonas calientes de cada franja.
TEST(PrediccionHorariaTest, ElModeloRedescubreLasZonasCalientesDeCadaFranja) {
    MapaArequipa mapa;
    HistorialIncidentes historial;
    ModeloPrediccion modelo(historial, mapa);
    std::mt19937 rng(2026);
    int id = 0;
    const int incidentesPorHora = CentralDespacho::TICKS_POR_HORA / 3;  // ≈ uno cada 3 ticks
    for (int dia = 0; dia < 3; ++dia)
        for (int hora = 0; hora < 24; ++hora)
            for (int k = 0; k < incidentesPorHora; ++k) {
                const auto inc = PatronDemanda::generar(id++, hora, 19, rng);
                historial.registrar(inc->getNodoUbicacion(), inc->getTipo(), hora);
            }
    for (int hora : {2, 8, 14, 20}) {
        std::set<int> esperado, predicho;
        for (const auto& z : PatronDemanda::zonasCalientes(hora)) esperado.insert(z.nodo);
        for (const auto& z : modelo.topZonas(2, hora)) predicho.insert(z.nodo);
        EXPECT_EQ(predicho, esperado) << "franja " << PatronDemanda::nombreFranja(hora);
    }
}
