// Datos que la interfaz muestra en la Fase A: eventos con detalle, ruta restante y
// respuesta media por hora simulada.
#include <gtest/gtest.h>
#include "core/Ambulancia.h"
#include "core/CentralDespacho.h"
#include "core/Incidente.h"
#include "patterns/IObserver.h"
#include "stats/Estadisticas.h"
#include <memory>
#include <string>
#include <vector>

namespace {
class Grabador : public IObserver {
public:
    void actualizar(const std::string& evento) override { eventos.push_back(evento); }
    std::vector<std::string> eventos;
    bool hay(const std::string& prefijo, const std::string& contiene) const {
        for (const auto& e : eventos)
            if (e.rfind(prefijo, 0) == 0 && e.find(contiene) != std::string::npos) return true;
        return false;
    }
};
}

TEST(EventosDetalladosTest, LaCentralDescribeRecepcionDespachoAtencionYRegreso) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    auto grabador = std::make_shared<Grabador>();
    central.suscribir(grabador);
    auto amb = std::make_shared<Ambulancia>(1, "AMB-07", 4);  // base: Yanahuara
    central.registrarUnidad(amb);
    central.recibirIncidente(std::make_shared<Incidente>(
        1, TipoIncidente::URGENCIA_MEDICA, 0, PrioridadIncidente::CRITICA));
    central.procesarCola();
    for (int i = 0; i < 30 && !(amb->estaLibre() && amb->getIncidentesAtendidos() == 1); ++i) amb->tick();
    central.desuscribir(grabador);

    EXPECT_TRUE(grabador->hay("incidente_recibido|", "Centro Histórico — Urgencia médica, Crítica"));
    EXPECT_TRUE(grabador->hay("unidad_asignada|", "AMB-07 → Centro Histórico"));
    EXPECT_TRUE(grabador->hay("incidente_atendido|", "AMB-07 atendió"));
    EXPECT_TRUE(grabador->hay("unidad_libre|", "AMB-07 disponible en Yanahuara"));
    central.reiniciar();
}

TEST(RutaRestanteTest, EmpiezaEnElNodoActualYSeAcortaAlAvanzar) {
    Ambulancia amb(1, "AMB", 10);  // Sachaca
    EXPECT_EQ(amb.getRutaRestante(), std::vector<int>{10});  // detenida: solo su nodo
    ASSERT_TRUE(amb.asignarIncidente(std::make_shared<Incidente>(
        1, TipoIncidente::URGENCIA_MEDICA, 0, PrioridadIncidente::ALTA)));
    amb.tick();  // Libre → EnRuta: en este tick se calcula la ruta (todavía no avanza)
    const auto ruta = amb.getRutaRestante();
    ASSERT_GE(ruta.size(), 2u);
    EXPECT_EQ(ruta.front(), 10);
    EXPECT_EQ(ruta.back(), 0);
    amb.tick();
    const auto despues = amb.getRutaRestante();
    EXPECT_EQ(despues.size(), ruta.size() - 1);
    EXPECT_EQ(despues.front(), amb.getNodoActual());
    EXPECT_EQ(despues.back(), 0);
}

TEST(EstadisticasPorHoraTest, AgrupaLaRespuestaPorHoraSimulada) {
    Estadisticas stats;
    EXPECT_TRUE(stats.respuestaMediaPorHora(10).empty());
    stats.registrarRespuesta(0, 2.0);   // hora 0
    stats.registrarRespuesta(9, 4.0);   // hora 0
    stats.registrarRespuesta(25, 6.0);  // hora 2
    const auto porHora = stats.respuestaMediaPorHora(10);
    ASSERT_EQ(porHora.size(), 2u);
    EXPECT_EQ(porHora[0].first, 0);
    EXPECT_DOUBLE_EQ(porHora[0].second, 3.0);
    EXPECT_EQ(porHora[1].first, 2);
    EXPECT_DOUBLE_EQ(porHora[1].second, 6.0);
    EXPECT_DOUBLE_EQ(stats.tiempoPromedioRespuesta(), 4.0);  // también cuenta para el promedio
    EXPECT_TRUE(stats.respuestaMediaPorHora(0).empty());
    stats.reset();
    EXPECT_TRUE(stats.respuestaMediaPorHora(10).empty());
}
