#include <gtest/gtest.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QFile>
#include <QPixmap>
#include <QStandardPaths>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QThread>
#include <QMouseEvent>
#include <QWheelEvent>
#include "core/Ambulancia.h"
#include "gui/MapaWidget.h"
#include "gui/MainWindow.h"
#include "gui/DialogoEscenario.h"
#include "core/CentralDespacho.h"
#include "core/Incidente.h"
#include "graph/MapaArequipa.h"

TEST(MapaGuiTest, RecursosPngRealesDe32Pixels) {
    for (const auto* nombre : {"ambulancia", "bombero", "serenazgo", "incendio",
                               "accidente", "robo", "urgencia_medica"}) {
        QPixmap icono(QString(":/icons/%1.png").arg(nombre));
        ASSERT_FALSE(icono.isNull()) << nombre;
        EXPECT_EQ(icono.size(), QSize(32, 32));
    }
}

TEST(MapaGuiTest, IncidentesSeDibujanYDesaparecenAlAtenderse) {
    MapaArequipa mapa;
    MapaWidget widget(mapa);
    widget.resize(900, 650);
    const auto vacio = widget.grab().toImage();
    std::vector<std::shared_ptr<Incidente>> incidentes;
    for (int i = 0; i < 4; ++i)
        incidentes.push_back(std::make_shared<Incidente>(i, static_cast<TipoIncidente>(i),
                                                        i, PrioridadIncidente::ALTA));
    widget.setIncidentes(incidentes);
    EXPECT_NE(widget.grab().toImage(), vacio);
    for (const auto& inc : incidentes) inc->marcarAtendido();
    EXPECT_EQ(widget.grab().toImage(), vacio);
    widget.setIncidentes({nullptr});
    EXPECT_EQ(widget.grab().toImage(), vacio);
}

TEST(MapaGuiTest, MovimientoInterpoladoYRetiradaDeUnidades) {
    MapaArequipa mapa;
    MapaWidget widget(mapa);
    widget.resize(900, 650);
    widget.setDuracionMovimiento(200);
    auto unidad = std::make_shared<Ambulancia>(1, "AMB", 0);
    widget.setUnidades({unidad});
    const auto inicio = widget.grab().toImage();
    unidad->avanzarNodo(4);
    QThread::msleep(20);
    QApplication::processEvents(); // detecta nuevo nodo, progreso inicial cero
    const auto origen = widget.grab().toImage();
    EXPECT_EQ(origen, inicio);
    QThread::msleep(60);
    QApplication::processEvents();
    const auto intermedio = widget.grab().toImage();
    EXPECT_NE(intermedio, inicio);
    QThread::msleep(220);
    QApplication::processEvents();
    const auto llegada = widget.grab().toImage();
    EXPECT_NE(llegada, intermedio);
    widget.setUnidades({});
    EXPECT_NE(widget.grab().toImage(), llegada);
}

namespace {
void rueda(QWidget& w, QPointF pos, int delta) {
    QWheelEvent ev(pos, pos, QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier,
                   Qt::NoScrollPhase, false);
    QApplication::sendEvent(&w, &ev);
}
void raton(QWidget& w, QEvent::Type tipo, QPointF pos, Qt::MouseButton boton, Qt::MouseButtons botones) {
    QMouseEvent ev(tipo, pos, pos, boton, botones, Qt::NoModifier);
    QApplication::sendEvent(&w, &ev);
}
}

TEST(MapaGuiTest, ZoomAncladoAlCursorArrastreYRestablecer) {
    MapaArequipa mapa;
    MapaWidget widget(mapa);
    widget.resize(900, 650);                 // área útil: centro en (450, 325)
    const auto inicial = widget.grab().toImage();

    rueda(widget, {450, 325}, -120);         // alejar en 1× no hace nada
    EXPECT_DOUBLE_EQ(widget.zoom(), 1.0);

    // Acercar 1 paso en (600,400): el punto bajo el cursor queda fijo ⇒ pan = (P - C)·(1 - z)
    rueda(widget, {600, 400}, 120);
    EXPECT_DOUBLE_EQ(widget.zoom(), 1.25);
    EXPECT_NEAR(widget.desplazamiento().x(), 150 * (1 - 1.25), 1e-9);
    EXPECT_NEAR(widget.desplazamiento().y(), 75 * (1 - 1.25), 1e-9);
    EXPECT_NE(widget.grab().toImage(), inicial);

    for (int i = 0; i < 20; ++i) rueda(widget, {450, 325}, 120);
    EXPECT_DOUBLE_EQ(widget.zoom(), MapaWidget::ZOOM_MAX);

    const QPointF antes = widget.desplazamiento();
    raton(widget, QEvent::MouseButtonPress, {450, 325}, Qt::LeftButton, Qt::LeftButton);
    raton(widget, QEvent::MouseMove, {500, 350}, Qt::NoButton, Qt::LeftButton);
    raton(widget, QEvent::MouseButtonRelease, {500, 350}, Qt::LeftButton, Qt::NoButton);
    EXPECT_NEAR(widget.desplazamiento().x() - antes.x(), 50.0, 1e-9);
    EXPECT_NEAR(widget.desplazamiento().y() - antes.y(), 25.0, 1e-9);

    // El arrastre no puede sacar el mapa de la vista.
    raton(widget, QEvent::MouseButtonPress, {450, 325}, Qt::LeftButton, Qt::LeftButton);
    raton(widget, QEvent::MouseMove, {5000, 5000}, Qt::NoButton, Qt::LeftButton);
    raton(widget, QEvent::MouseButtonRelease, {5000, 5000}, Qt::LeftButton, Qt::NoButton);
    EXPECT_LE(widget.desplazamiento().x(), 836 * (MapaWidget::ZOOM_MAX - 1) / 2 + 1e-9);

    raton(widget, QEvent::MouseButtonDblClick, {450, 325}, Qt::LeftButton, Qt::LeftButton);
    EXPECT_DOUBLE_EQ(widget.zoom(), 1.0);
    EXPECT_EQ(widget.desplazamiento(), QPointF(0, 0));
    EXPECT_EQ(widget.grab().toImage(), inicial);
}

TEST(MainWindowGuiTest, InicioPausaReanudacionToggleYReinicio) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        MainWindow window;
        auto* iniciar = window.findChild<QPushButton*>("iniciarSimulacion");
        auto* pausar = window.findChild<QPushButton*>("pausarSimulacion");
        auto* prediccion = window.findChild<QCheckBox*>("reubicacionPreventiva");
        ASSERT_NE(iniciar, nullptr); ASSERT_NE(pausar, nullptr); ASSERT_NE(prediccion, nullptr);
        window.findChild<QSpinBox*>("velocidadSimulacion")->setValue(100);
        EXPECT_EQ(central.getUnidades().size(), 8u);
        iniciar->click(); EXPECT_FALSE(iniciar->isEnabled());
        prediccion->setChecked(true); EXPECT_TRUE(central.reubicacionPreventiva());
        window.findChild<QComboBox*>("estrategiaDespacho")->setCurrentIndex(2);
        pausar->click(); EXPECT_TRUE(iniciar->isEnabled());
        iniciar->click(); EXPECT_FALSE(iniciar->isEnabled());
        window.findChild<QPushButton*>("detenerSimulacion")->click();
        EXPECT_TRUE(iniciar->isEnabled());
        window.findChild<QPushButton*>("nuevoEscenario")->click();
        EXPECT_FALSE(central.reubicacionPreventiva());
        EXPECT_FALSE(prediccion->isChecked());  // la casilla refleja el estado real de la central
        EXPECT_TRUE(central.getIncidentesActivos().empty());
        EXPECT_TRUE(central.comparacionPrediccion().empty());
    }
    central.reiniciar();
}

TEST(MapaGuiTest, ClicSeleccionaUnaUnidadYClicVacioLaDeselecciona) {
    MapaArequipa mapa;
    MapaWidget widget(mapa);
    widget.resize(900, 650);
    auto amb = std::make_shared<Ambulancia>(1, "AMB", 10);
    widget.setUnidades({amb});
    widget.grab();  // dibuja una vez: así el mapa conoce dónde quedó cada unidad
    EXPECT_EQ(widget.unidadSeleccionada(), -1);
    const QPointF sobreUnidad = widget.pixelDeNodo(10);
    raton(widget, QEvent::MouseButtonPress, sobreUnidad, Qt::LeftButton, Qt::LeftButton);
    raton(widget, QEvent::MouseButtonRelease, sobreUnidad, Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(widget.unidadSeleccionada(), 1);
    widget.grab();  // con selección también dibuja sin errores
    const QPointF vacio = widget.pixelDeNodo(17);  // Yura: sin unidades
    raton(widget, QEvent::MouseButtonPress, vacio, Qt::LeftButton, Qt::LeftButton);
    raton(widget, QEvent::MouseButtonRelease, vacio, Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(widget.unidadSeleccionada(), -1);
}

TEST(MainWindowGuiTest, TablaConEstadoYPestanaDeRespuesta) {
    CentralDespacho::instancia().reiniciar();
    {
        MainWindow window;
        QMetaObject::invokeMethod(&window, "onTickSimulacion", Qt::DirectConnection);
        auto* tabla = window.findChild<QTableWidget*>();
        ASSERT_NE(tabla, nullptr);
        ASSERT_EQ(tabla->columnCount(), 5);
        EXPECT_EQ(tabla->horizontalHeaderItem(2)->text(), "Estado");
        ASSERT_EQ(tabla->rowCount(), 8);
        EXPECT_EQ(tabla->item(0, 2)->text(), "Libre");
        auto* pestanas = window.findChild<QTabWidget*>();
        ASSERT_NE(pestanas, nullptr);
        EXPECT_EQ(pestanas->count(), 2);
        EXPECT_EQ(pestanas->tabText(1), "Respuesta");
    }
    CentralDespacho::instancia().reiniciar();
}

TEST(MainWindowGuiTest, ClicDerechoEnUnDistritoCreaUnIncidenteManual) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        MainWindow window;
        auto* mapa = window.findChild<MapaWidget*>();
        ASSERT_NE(mapa, nullptr);
        mapa->resize(900, 650);
        EXPECT_EQ(mapa->nodoEn(mapa->pixelDeNodo(17)), 17);   // Yura
        EXPECT_EQ(mapa->nodoEn(QPointF(-50, -50)), -1);       // fuera del mapa: sin menú
        auto menu = mapa->crearMenuIncidente(17);
        QAction* critica = nullptr;
        for (auto* accion : menu->actions())
            if (accion->menu() && accion->text() == "Robo")
                for (auto* sub : accion->menu()->actions())
                    if (sub->text() == QString::fromUtf8("Crítica")) critica = sub;
        ASSERT_NE(critica, nullptr);
        critica->trigger();
        const auto pendientes = central.getIncidentesPendientes();
        ASSERT_EQ(pendientes.size(), 1u);
        EXPECT_EQ(pendientes[0]->getNodoUbicacion(), 17);
        EXPECT_EQ(pendientes[0]->getTipo(), TipoIncidente::ROBO);
        EXPECT_EQ(pendientes[0]->getPrioridad(), PrioridadIncidente::CRITICA);
        EXPECT_GE(pendientes[0]->getId(), 1000000);  // rango propio de los manuales
    }
    central.reiniciar();
}

TEST(MainWindowGuiTest, ConfigurarEscenarioCambiaLaFlotaYElDialogoConservaLosValores) {
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        MainWindow window;
        ASSERT_NE(window.findChild<QPushButton*>("configurarEscenario"), nullptr);
        ConfiguracionEscenario c;
        c.ambulancias = 5; c.bomberos = 1; c.serenazgos = 2;
        c.demanda.ticksPorIncidente = 6; c.demanda.probZonaCaliente = 0.45; c.demanda.semilla = 99;
        window.aplicarConfiguracion(c);
        EXPECT_EQ(central.getUnidades().size(), 8u);
        EXPECT_EQ(central.getUnidades().back()->getNombre(), "SER-02");

        DialogoEscenario dialogo(window.configuracion());
        EXPECT_EQ(dialogo.findChild<QSpinBox*>("flotaAmbulancias")->value(), 5);
        EXPECT_EQ(dialogo.findChild<QSpinBox*>("ticksPorIncidente")->value(), 6);
        EXPECT_EQ(dialogo.findChild<QSpinBox*>("porcentajeZonasCalientes")->value(), 45);
        EXPECT_TRUE(dialogo.findChild<QCheckBox*>("semillaFija")->isChecked());
        dialogo.findChild<QSpinBox*>("flotaBomberos")->setValue(3);
        dialogo.findChild<QCheckBox*>("semillaFija")->setChecked(false);
        const auto leida = dialogo.configuracion();
        EXPECT_EQ(leida.bomberos, 3);
        EXPECT_DOUBLE_EQ(leida.demanda.probZonaCaliente, 0.45);
        EXPECT_FALSE(leida.demanda.semilla.has_value());

        window.findChild<QPushButton*>("nuevoEscenario")->click();  // conserva la configuración
        EXPECT_EQ(central.getUnidades().size(), 8u);
        window.aplicarConfiguracion(ConfiguracionEscenario{});
        EXPECT_EQ(central.getUnidades().size(), 8u);
        EXPECT_EQ(central.getUnidades()[3]->getNombre(), "BOM-01");
    }
    central.reiniciar();
}

TEST(MainWindowGuiTest, ElHistorialSeGuardaAlCerrarYSeCargaAlAbrir) {
    QStandardPaths::setTestModeEnabled(true);  // carpeta de pruebas, no la de la usuaria
    MainWindow::setPersistenciaHistorial(true);
    QFile::remove(MainWindow::rutaHistorial());
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    {
        MainWindow window;
        central.recibirIncidente(std::make_shared<Incidente>(1, TipoIncidente::ROBO, 7, PrioridadIncidente::MEDIA));
        central.recibirIncidente(std::make_shared<Incidente>(2, TipoIncidente::ROBO, 7, PrioridadIncidente::MEDIA));
    }  // al cerrar se guarda
    EXPECT_TRUE(QFile::exists(MainWindow::rutaHistorial()));
    central.reiniciar();
    {
        MainWindow window;  // al abrir se carga
        EXPECT_EQ(central.getHistorialIncidentes().size(), 2u);
        window.findChild<QPushButton*>("nuevoEscenario")->click();
        EXPECT_EQ(central.getHistorialIncidentes().size(), 2u);  // "Nuevo escenario" conserva
        ConfiguracionEscenario olvidar;
        olvidar.conservarHistorial = false;
        window.aplicarConfiguracion(olvidar);
        EXPECT_TRUE(central.getHistorialIncidentes().empty());
    }
    QFile::remove(MainWindow::rutaHistorial());
    MainWindow::setPersistenciaHistorial(false);
    QStandardPaths::setTestModeEnabled(false);
    central.reiniciar();
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    // Sin historial persistente: los tests no leen ni pisan el historial real de la usuaria.
    MainWindow::setPersistenciaHistorial(false);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
