// Capturas reales de los widgets Qt; no se construyen imágenes de una UI ficticia.
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFontDatabase>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QTabWidget>
#include <QTimer>
#include <QWheelEvent>
#include "gui/MainWindow.h"
#include "gui/DialogoEscenario.h"
#include "gui/MapaWidget.h"
#include "core/CentralDespacho.h"
#include "core/Incidente.h"
#include "core/Unidad.h"
#include "threading/PatronDemanda.h"
#include <random>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    MainWindow::setPersistenciaHistorial(false);  // capturas reproducibles: sin historial previo
    app.setStyle("Fusion");
    // En offscreen puede no estar disponible la fuente del escritorio.
    // Se permite una fuente local explícita para exportar texto legible.
    if (argc > 2) {
        const int id = QFontDatabase::addApplicationFont(QString::fromLocal8Bit(argv[2]));
        const auto familias = QFontDatabase::applicationFontFamilies(id);
        if (familias.isEmpty()) return 2;
        app.setFont(QFont(familias.front(), 10));
        QFont::insertSubstitution("Sans Serif", familias.front());
    }
    const QString destino = argc > 1 ? QString::fromLocal8Bit(argv[1]) : "docs/capturas";
    QDir().mkpath(destino);
    auto& central = CentralDespacho::instancia();
    central.reiniciar();
    MainWindow window;
    window.show();
    // Escenario fijo para que se vean los cuatro tipos y un caso esperando recurso.
    for (int i = 0; i < 4; ++i)
        central.recibirIncidente(std::make_shared<Incidente>(1000 + i,
            static_cast<TipoIncidente>(i), i + 10, PrioridadIncidente::ALTA));
    bool correcto = true;
    const auto avanzar = [&](int pasos) {
        for (int paso = 0; paso < pasos; ++paso) {
            central.avanzarReloj(1);  // mismo reloj que usa el generador en la app
            central.procesarCola();
            for (const auto& unidad : central.getUnidades()) unidad->tick();
        }
    };
    // Clic (presionar + soltar) sobre el mapa, como lo haría el usuario.
    const auto clic = [&](MapaWidget* mapa, const QPointF& pos) {
        QMouseEvent pr(QEvent::MouseButtonPress, pos, mapa->mapToGlobal(pos), Qt::LeftButton,
                       Qt::LeftButton, Qt::NoModifier);
        QMouseEvent re(QEvent::MouseButtonRelease, pos, mapa->mapToGlobal(pos), Qt::LeftButton,
                       Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(mapa, &pr);
        QApplication::sendEvent(mapa, &re);
    };
    QTimer::singleShot(150, [&] {
        correcto &= window.grab().save(destino + "/incidentes.png");
        // Primer ciclo sin prevención, avanzando el mismo motor de estados.
        // Tras 3 pasos las unidades van en camino: captura del despacho en curso.
        avanzar(3);
        QMetaObject::invokeMethod(&window, "onTickSimulacion", Qt::DirectConnection);
    });
    QTimer::singleShot(900, [&] {
        correcto &= window.grab().save(destino + "/despacho.png");
        // Seleccionar con clic la primera unidad en ruta: el mapa muestra su ruta Dijkstra y su ficha.
        auto* mapa = window.findChild<MapaWidget*>();
        mapa->grab();
        for (const auto& u : central.getUnidades()) {
            if (u->getEstadoNombre() != "EnRuta") continue;
            const QPointF base = mapa->pixelDeNodo(u->getNodoActual());
            for (int dx = -16; dx <= 16 && mapa->unidadSeleccionada() != u->getId(); dx += 4)
                for (int dy = -16; dy <= 16 && mapa->unidadSeleccionada() != u->getId(); dy += 4)
                    clic(mapa, base + QPointF(dx, dy));
            break;
        }
        correcto &= mapa->unidadSeleccionada() >= 0 && window.grab().save(destino + "/seleccion.png");
        clic(mapa, mapa->pixelDeNodo(17));  // clic en Yura (vacío): cierra la ficha
        avanzar(57);
        window.findChild<QCheckBox*>("reubicacionPreventiva")->setChecked(true);
        for (int i = 0; i < 4; ++i)
            central.recibirIncidente(std::make_shared<Incidente>(2000 + i,
                static_cast<TipoIncidente>(i), i + 10, PrioridadIncidente::ALTA));
        avanzar(60);
        QMetaObject::invokeMethod(&window, "onTickSimulacion", Qt::DirectConnection);
        QTimer::singleShot(700, [&] {
            correcto &= window.grab().save(destino + "/comparacion.png");
            // Zoom 3.8× (6 pasos de rueda) anclado cerca del Centro Histórico.
            auto* mapa = window.findChild<MapaWidget*>();
            const QPointF cursor(459, 386);
            for (int i = 0; i < 6; ++i) {
                QWheelEvent rueda(cursor, mapa->mapToGlobal(cursor), QPoint(), QPoint(0, 120),
                                  Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QApplication::sendEvent(mapa, &rueda);
            }
            correcto &= window.grab().save(destino + "/zoom.png");
            // Dos días de demanda por franjas (semilla fija) para la pestaña "Respuesta".
            for (int i = 0; i < 6; ++i) {
                QWheelEvent rueda(cursor, mapa->mapToGlobal(cursor), QPoint(), QPoint(0, -120),
                                  Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QApplication::sendEvent(mapa, &rueda);
            }
            std::mt19937 rng(5);
            for (int id = 3000; id < 3160; ++id) {
                avanzar(3);
                central.recibirIncidente(PatronDemanda::generar(id, central.horaSimulada(), 19, rng));
            }
            QMetaObject::invokeMethod(&window, "onTickSimulacion", Qt::DirectConnection);
            window.findChild<QTabWidget*>()->setCurrentIndex(1);
            QTimer::singleShot(300, [&] {
                correcto &= window.grab().save(destino + "/respuesta.png");
                // Entrada personalizable: menú del clic derecho sobre Yura (un QMenu es una ventana
                // emergente aparte; se compone sobre la captura en la posición donde se abriría).
                QImage conMenu = window.grab().toImage();
                // Se busca de nuevo: el `mapa` del lambda externo ya no existe cuando corre este.
                auto* mapa = window.findChild<MapaWidget*>();
                auto menu = mapa->crearMenuIncidente(17);
                menu->adjustSize();
                QMenu* sub = nullptr;
                for (auto* a : menu->actions()) if (a->menu() && a->text() == "Incendio") sub = a->menu();
                QPainter p(&conMenu);
                const QPoint pos = mapa->mapTo(&window, mapa->pixelDeNodo(17).toPoint()) + QPoint(6, 6);
                p.drawPixmap(pos, menu->grab());
                if (sub) {
                    sub->adjustSize();
                    p.drawPixmap(pos + QPoint(menu->width() - 2, menu->actionGeometry(menu->actions()[2]).top()),
                                 sub->grab());
                }
                p.end();
                correcto &= conMenu.save(destino + "/menu_incidente.png");
                ConfiguracionEscenario config;
                config.ambulancias = 5;
                config.demanda.semilla = 2026;
                DialogoEscenario dialogo(config);
                dialogo.adjustSize();
                correcto &= dialogo.grab().save(destino + "/configurar.png");
                app.exit(correcto ? 0 : 1);
            });
        });
    });
    const int resultado = app.exec();
    return resultado;
}
