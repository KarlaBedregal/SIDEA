#include <gtest/gtest.h>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPixmap>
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

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
