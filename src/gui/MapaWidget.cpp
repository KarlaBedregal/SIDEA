#include "MapaWidget.h"
#include "graph/MapaArequipa.h"
#include "core/Unidad.h"
#include "core/Incidente.h"
#include <QContextMenuEvent>
#include <QFile>
#include <QIcon>
#include <QMenu>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QColor>
#include <QFontMetricsF>
#include <QString>
#include <QTextStream>
#include <QTimer>
#include <QRectF>
#include <QPolygonF>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <limits>

void MapaWidget::setDuracionMovimiento(int ms) {
    m_duracionMovimientoMs = qMax(16, ms);
}

MapaWidget::MapaWidget(const MapaArequipa& mapa, QWidget* parent)
    : QWidget(parent), m_mapa(mapa) {
    setMinimumSize(800, 600);
    setMouseTracking(true);

    m_timerAnimacion = new QTimer(this);
    m_timerAnimacion->setInterval(16);
    connect(m_timerAnimacion, &QTimer::timeout, this, &MapaWidget::avanzarAnimacion);
    m_timerAnimacion->start();

    // Mapa OSM embebido en resources.qrc: funciona en cualquier PC y desde cualquier carpeta.
    const QString rutaMapa = QStringLiteral(":/mapa/mapa_arequipa.png");
    QFile bboxFile(QStringLiteral(":/mapa/mapa_bbox.txt"));
    if (QFile::exists(rutaMapa) && bboxFile.open(QIODevice::ReadOnly)) {
        QTextStream ts(&bboxFile);
        double latNW, lonNW, latSE, lonSE;
        ts >> latNW >> lonNW >> latSE >> lonSE;
        if (ts.status() == QTextStream::Ok)
            cargarMapaFondo(rutaMapa, latNW, lonNW, latSE, lonSE);
    }
}

void MapaWidget::cargarMapaFondo(const QString& ruta, double latNW, double lonNW, double latSE, double lonSE) {
    m_mapaFondo.load(ruta);
    // Esquinas geográficas de la imagen → coordenadas del grafo con la MISMA proyección
    // (Web Mercator) que usan los nodos: así fondo y nodos no pueden desalinearse.
    const auto nw = MapaArequipa::proyectar(latNW, lonNW);
    const auto se = MapaArequipa::proyectar(latSE, lonSE);
    m_bboxFondo = QRectF(QPointF(nw.x, nw.y), QPointF(se.x, se.y));
    actualizar();
}

MapaWidget::Transform MapaWidget::calcTransform() const {
    const auto nodos = m_mapa.grafo().nodos();
    qreal minX = std::numeric_limits<qreal>::max();
    qreal maxX = std::numeric_limits<qreal>::lowest();
    qreal minY = std::numeric_limits<qreal>::max();
    qreal maxY = std::numeric_limits<qreal>::lowest();
    for (int id : nodos) {
        const auto pos = m_mapa.posicion(id);
        minX = std::min(minX, (qreal)pos.x);
        maxX = std::max(maxX, (qreal)pos.x);
        minY = std::min(minY, (qreal)pos.y);
        maxY = std::max(maxY, (qreal)pos.y);
    }
    const QRectF area = QRectF(contentsRect()).adjusted(32, 32, -32, -32);
    const qreal escalaBase = (area.width() > 0 && area.height() > 0)
        ? std::min(area.width() / std::max(maxX - minX, 1.0),
                   area.height() / std::max(maxY - minY, 1.0))
        : 1.0;
    // El zoom multiplica la escala "encajar todo"; el desplazamiento se suma en píxeles.
    return { escalaBase * m_zoom, (minX + maxX) / 2.0, (minY + maxY) / 2.0, area, m_pan };
}

QPointF MapaWidget::grafoAPixel(const QPointF& punto, const Transform& t) {
    return { t.area.center().x() + (punto.x() - t.cx) * t.escala + t.pan.x(),
             t.area.center().y() + (punto.y() - t.cy) * t.escala + t.pan.y() };
}

void MapaWidget::restablecerVista() {
    m_zoom = 1.0;
    m_pan = {0.0, 0.0};
    actualizar();
}

// Con zoom z el contenido mide z veces el área: solo se permite mover hasta su borde.
void MapaWidget::limitarDesplazamiento() {
    const QRectF area = QRectF(contentsRect()).adjusted(32, 32, -32, -32);
    const qreal maxX = area.width() * (m_zoom - 1.0) / 2.0;
    const qreal maxY = area.height() * (m_zoom - 1.0) / 2.0;
    m_pan.setX(std::clamp(m_pan.x(), -maxX, maxX));
    m_pan.setY(std::clamp(m_pan.y(), -maxY, maxY));
}

void MapaWidget::wheelEvent(QWheelEvent* event) {
    const qreal pasos = event->angleDelta().y() / 120.0;   // 1 paso de rueda = 120
    if (pasos == 0.0) { event->ignore(); return; }
    const qreal zoomNuevo = std::clamp(m_zoom * std::pow(1.25, pasos), ZOOM_MIN, ZOOM_MAX);
    if (zoomNuevo == m_zoom) { event->accept(); return; }
    // Zoom anclado al cursor: el punto bajo el mouse no se mueve.
    // pixel = C + (g - c)·s·z + pan  ⇒  pan' = pixel - C - (pixel - C - pan)·(z'/z)
    const QPointF C = QRectF(contentsRect()).adjusted(32, 32, -32, -32).center();
    const QPointF cursor = event->position();
    m_pan = cursor - C - (cursor - C - m_pan) * (zoomNuevo / m_zoom);
    m_zoom = zoomNuevo;
    limitarDesplazamiento();
    actualizar();
    event->accept();
}

void MapaWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) m_inicioClic = event->position();
    if (event->button() == Qt::LeftButton && m_zoom > ZOOM_MIN) {
        m_arrastrando = true;
        m_ultimoArrastre = event->position();
        setCursor(Qt::ClosedHandCursor);
    }
    QWidget::mousePressEvent(event);
}

void MapaWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_arrastrando) {
        m_arrastrando = false;
        unsetCursor();
    }
    // Un clic (sin arrastre) selecciona la unidad bajo el cursor; en un lugar vacío, la deselecciona.
    if (event->button() == Qt::LeftButton) {
        const QPointF d = event->position() - m_inicioClic;
        if (d.x() * d.x() + d.y() * d.y() <= 16.0) {
            m_unidadSeleccionada = unidadEn(event->position());
            actualizar();
        }
    }
    QWidget::mouseReleaseEvent(event);
}

void MapaWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) restablecerVista();
    QWidget::mouseDoubleClickEvent(event);
}

void MapaWidget::setUnidades(const std::vector<std::shared_ptr<Unidad>>& unidades) {
    m_unidades = unidades;
    std::unordered_map<int, bool> unidadesActuales;
    for (const auto& unidad : m_unidades) {
        if (!unidad) continue;
        const int id = unidad->getId();
        unidadesActuales.emplace(id, true);
        if (m_animaciones.find(id) == m_animaciones.end()) {
            const int nodo = unidad->getNodoActual();
            m_animaciones.emplace(id, AnimacionUnidad{nodo, nodo, 1.0});
        }
    }
    for (auto it = m_animaciones.begin(); it != m_animaciones.end();) {
        if (unidadesActuales.find(it->first) == unidadesActuales.end())
            it = m_animaciones.erase(it);
        else
            ++it;
    }
    actualizar();
}

void MapaWidget::setIncidentes(const std::vector<std::shared_ptr<Incidente>>& incidentes) {
    m_incidentes = incidentes;
    actualizar();
}

void MapaWidget::setZonasRiesgo(const std::vector<PrediccionZona>& zonas) {
    m_zonasRiesgo = zonas;
    actualizar();
}

void MapaWidget::setHoraSimulada(int hora, const QString& franja, const QString& proxima) {
    m_textoHora = QStringLiteral("%1:00 · %2").arg(hora, 2, 10, QChar('0')).arg(franja);
    m_textoProxima = proxima;
    actualizar();
}

void MapaWidget::actualizar() { update(); }

void MapaWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    dibujarFondo(p);
    dibujarGrafo(p);
    dibujarIncidentes(p);
    dibujarSeleccion(p);   // la ruta va debajo de las unidades
    dibujarUnidades(p);
    dibujarPanelPrediccion(p);
    dibujarLeyenda(p);
    dibujarAyudaVista(p);
}

QSize MapaWidget::sizeHint() const { return {900, 650}; }

void MapaWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_arrastrando) {
        m_pan += event->position() - m_ultimoArrastre;
        m_ultimoArrastre = event->position();
        limitarDesplazamiento();
        actualizar();
        QWidget::mouseMoveEvent(event);
        return;
    }
    const int nodoCercano = nodoEn(event->position());
    if (nodoCercano != m_nodoSobrevolado) {
        m_nodoSobrevolado = nodoCercano;
        if (nodoCercano >= 0) {
            setToolTip(QStringLiteral("%1 · clic derecho: nuevo incidente")
                           .arg(QString::fromStdString(m_mapa.nombreZona(nodoCercano))));
            setCursor(Qt::PointingHandCursor);
        } else {
            setToolTip(QString());
            unsetCursor();
        }
        actualizar();
    }
    QWidget::mouseMoveEvent(event);
}

QPointF MapaWidget::nodoAPixel(int nodo) const {
    const auto pos = m_mapa.posicion(nodo);
    const auto t = calcTransform();
    if (t.area.width() <= 0 || t.area.height() <= 0) return t.area.center();
    return grafoAPixel({pos.x, pos.y}, t);
}

void MapaWidget::dibujarFondo(QPainter& p) {
    if (m_mapaFondo.isNull() || !m_bboxFondo.isValid()) return;
    const auto t = calcTransform();
    if (t.area.width() <= 0 || t.area.height() <= 0) return;

    // Misma transformación que los nodos: el fondo acompaña el zoom y el desplazamiento.
    const QRectF dest(grafoAPixel(m_bboxFondo.topLeft(), t),
                      grafoAPixel(m_bboxFondo.bottomRight(), t));

    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setOpacity(0.70);
    p.drawPixmap(dest, m_mapaFondo, QRectF(m_mapaFondo.rect()));
    p.setOpacity(1.0);
    // Atribución exigida por la licencia de OpenStreetMap (ODbL / CC BY-SA).
    const QString credito = QStringLiteral("© OpenStreetMap contributors");
    const QFont f(QStringLiteral("Sans Serif"), 7);
    p.setFont(f);
    const QFontMetricsF metricas(f);
    const QRectF caja(contentsRect().right() - metricas.horizontalAdvance(credito) - 14,
                      contentsRect().bottom() - 20, metricas.horizontalAdvance(credito) + 8, 15);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 200));
    p.drawRect(caja);
    p.setPen(QColor("#333333"));
    p.drawText(caja, Qt::AlignCenter, credito);
    p.restore();
}

void MapaWidget::dibujarAyudaVista(QPainter& p) {
    p.save();
    QFont f(QStringLiteral("Sans Serif"), 8);
    p.setFont(f);
    const QString texto = m_zoom > ZOOM_MIN
        ? QStringLiteral("Zoom %1× · arrastrar: mover · doble clic: restablecer · clic derecho: incidente")
              .arg(m_zoom, 0, 'f', 1)
        : QStringLiteral("Rueda del mouse: zoom · clic derecho en un distrito: nuevo incidente");
    const QFontMetricsF metricas(f);
    const QRectF caja(contentsRect().left() + 6, contentsRect().bottom() - 24,
                      metricas.horizontalAdvance(texto) + 12, 18);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 200));
    p.drawRoundedRect(caja, 3, 3);
    p.setPen(QColor("#17324D"));
    p.drawText(caja, Qt::AlignCenter, texto);
    p.restore();
}

void MapaWidget::dibujarGrafo(QPainter& p) {
    const auto& grafo = m_mapa.grafo();
    auto nodos = grafo.nodos();
    std::sort(nodos.begin(), nodos.end());

    // Aristas — más visibles sobre el mapa
    p.setPen(QPen(QColor("#1A5276"), 2.0));
    for (int origen : nodos) {
        for (const auto& arista : grafo.vecinos(origen)) {
            if (origen < arista.destino)
                p.drawLine(nodoAPixel(origen), nodoAPixel(arista.destino));
        }
    }

    // Halos de zonas de riesgo
    for (std::size_t i = 0; i < m_zonasRiesgo.size(); ++i) {
        const QPointF centro = nodoAPixel(m_zonasRiesgo[i].nodo);
        const qreal radio = 16.0 + static_cast<qreal>(m_zonasRiesgo.size() - i) * 3.0;
        QColor color("#D84343");
        color.setAlpha(70);
        p.setPen(QPen(QColor("#B83232"), 2.0));
        p.setBrush(color);
        p.drawEllipse(centro, radio, radio);
    }

    p.setFont(QFont(QStringLiteral("Sans Serif"), 8));
    const QFontMetricsF metricas(p.font());
    const QRectF limites(contentsRect());
    constexpr qreal radio = 8.0;

    for (int id : nodos) {
        const QPointF centro = nodoAPixel(id);
        const auto posicion = m_mapa.posicion(id);
        const bool sobrevolado = id == m_nodoSobrevolado;
        const bool zonaRiesgo = std::any_of(m_zonasRiesgo.begin(), m_zonasRiesgo.end(),
            [id](const PrediccionZona& z) { return z.nodo == id; });

        p.setPen(QPen(sobrevolado ? QColor("#A65B00") :
                      (zonaRiesgo  ? QColor("#B83232") : QColor("#17324D")), 1.5));
        p.setBrush(sobrevolado ? QColor("#FFD27A") :
                   (zonaRiesgo  ? QColor("#FFE0E0") : QColor("#D6EAF8")));
        const qreal r = sobrevolado ? radio + 3.0 : radio;
        p.drawEllipse(centro, r, r);

        const QString nombre = QString::fromStdString(posicion.zona);
        const qreal aw = metricas.horizontalAdvance(nombre);
        const qreal ah = metricas.height();
        qreal x = centro.x() + r + 4.0;
        if (x + aw > limites.right() - 4.0) x = centro.x() - r - 4.0 - aw;
        const qreal y = std::clamp(centro.y() - ah / 2.0,
            limites.top() + 2.0,
            std::max(limites.top() + 2.0, limites.bottom() - ah - 2.0));

        // Fondo blanco semitransparente detrás del texto para legibilidad
        QColor bgTexto(255, 255, 255, 170);
        p.setBrush(bgTexto);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(x - 1, y, aw + 2, ah), 2, 2);

        p.setPen(zonaRiesgo ? QColor("#8F2525") : QColor("#0A2744"));
        p.setBrush(Qt::NoBrush);
        p.drawText(QRectF(x, y, aw + 2.0, ah), Qt::AlignLeft | Qt::AlignVCenter, nombre);
    }

}

const QPixmap& MapaWidget::icono(const QString& nombre) const {
    auto it = m_iconos.find(nombre);
    if (it == m_iconos.end())
        it = m_iconos.insert(nombre, QPixmap(QStringLiteral(":/icons/%1.png").arg(nombre)));
    return *it;
}

namespace {
QString nombreIconoIncidente(TipoIncidente tipo) {
    switch (tipo) {
        case TipoIncidente::INCENDIO:        return QStringLiteral("incendio");
        case TipoIncidente::ACCIDENTE:       return QStringLiteral("accidente");
        case TipoIncidente::ROBO:            return QStringLiteral("robo");
        case TipoIncidente::URGENCIA_MEDICA: return QStringLiteral("urgencia_medica");
    }
    return {};
}
constexpr qreal PI = 3.14159265358979323846;

// Color del aro según el tipo de unidad (mismo en el mapa, la leyenda y la ruta seleccionada).
QColor colorUnidad(const std::string& tipo) {
    if (tipo == "Ambulancia") return QColor("#D64545");
    if (tipo == "Bombero") return QColor("#E67E22");
    if (tipo == "Serenazgo") return QColor("#2864A5");
    return QColor("#2E86AB");
}

// Caja blanca semitransparente con varias líneas de texto; la primera en negrita y color.
void dibujarCaja(QPainter& p, const QPointF& esquina, const QStringList& lineas,
                 const QColor& colorTitulo, bool anclarDerecha = false) {
    QFont normal(QStringLiteral("Sans Serif"), 8);
    QFont negrita = normal;
    negrita.setBold(true);
    const QFontMetricsF mn(normal), mb(negrita);
    qreal ancho = 0;
    for (int i = 0; i < lineas.size(); ++i)
        ancho = std::max(ancho, (i == 0 ? mb : mn).horizontalAdvance(lineas[i]));
    const qreal alto = mn.height() + 2;
    QRectF caja(esquina, QSizeF(ancho + 14, alto * lineas.size() + 8));
    if (anclarDerecha) caja.moveRight(esquina.x());
    p.setPen(QPen(QColor(0, 0, 0, 40), 1));
    p.setBrush(QColor(255, 255, 255, 215));
    p.drawRoundedRect(caja, 4, 4);
    for (int i = 0; i < lineas.size(); ++i) {
        p.setFont(i == 0 ? negrita : normal);
        p.setPen(i == 0 ? colorTitulo : QColor("#17324D"));
        p.drawText(QRectF(caja.left() + 7, caja.top() + 4 + i * alto, ancho + 2, alto),
                   Qt::AlignLeft | Qt::AlignVCenter, lineas[i]);
    }
}

QString textoEstado(const std::string& estado, bool enMovimiento) {
    if (estado == "EnRuta") return QStringLiteral("en ruta al incidente");
    if (estado == "Atendiendo") return QStringLiteral("atendiendo");
    if (estado == "Regresando") return QStringLiteral("regresando a su base");
    if (estado == "Libre" && enMovimiento) return QStringLiteral("libre, reubicándose (prevención)");
    return QString::fromStdString(estado).toLower();
}
}

void MapaWidget::dibujarIncidentes(QPainter& p) {
    p.save();
    for (const auto& inc : m_incidentes) {
        if (!inc || inc->estaAtendido()) continue;
        const QPointF pos = nodoAPixel(inc->getNodoUbicacion());

        // Halo naranja: marca "emergencia pendiente" aunque el ícono sea pequeño.
        QColor fondo("#FF8C00");
        fondo.setAlpha(120);
        p.setPen(QPen(QColor("#CC5500"), 2));
        p.setBrush(fondo);
        p.drawEllipse(pos, 15.0, 15.0);

        const QPixmap& img = icono(nombreIconoIncidente(inc->getTipo()));
        if (!img.isNull()) {
            p.drawPixmap(QRectF(pos.x() - 11.0, pos.y() - 11.0, 22.0, 22.0), img, img.rect());
            continue;
        }
        // Respaldo si el recurso no estuviera disponible: letra del tipo.
        p.setPen(Qt::white);
        QFont f; f.setBold(true); f.setPixelSize(10);
        p.setFont(f);
        QString letra = "!";
        switch (inc->getTipo()) {
            case TipoIncidente::ACCIDENTE:       letra = "A"; break;
            case TipoIncidente::INCENDIO:        letra = "I"; break;
            case TipoIncidente::ROBO:            letra = "R"; break;
            case TipoIncidente::URGENCIA_MEDICA: letra = "M"; break;
        }
        p.drawText(QRectF(pos.x() - 5.5, pos.y() - 5.5, 11.0, 11.0), Qt::AlignCenter, letra);
    }
    p.restore();
}

void MapaWidget::dibujarUnidades(QPainter& p) {
    p.save();
    // 1) Posición base de cada unidad (interpolada si se está moviendo).
    std::vector<QPointF> centros(m_unidades.size());
    std::unordered_map<int, std::vector<std::size_t>> detenidasPorNodo;
    for (std::size_t i = 0; i < m_unidades.size(); ++i) {
        const auto& unidad = m_unidades[i];
        if (!unidad) continue;
        int nodo = unidad->getNodoActual();
        bool detenida = true;
        centros[i] = nodoAPixel(nodo);
        const auto it = m_animaciones.find(unidad->getId());
        if (it != m_animaciones.end()) {
            const auto& anim = it->second;
            centros[i] = nodoAPixel(anim.nodoDesde)
                + (nodoAPixel(anim.nodoHasta) - nodoAPixel(anim.nodoDesde)) * anim.progreso;
            nodo = anim.nodoHasta;
            detenida = anim.progreso >= 1.0;
        }
        if (detenida) detenidasPorNodo[nodo].push_back(i);
    }
    // 2) Varias unidades detenidas en el mismo nodo se reparten en abanico para no taparse.
    for (const auto& [nodo, indices] : detenidasPorNodo) {
        if (indices.size() < 2) continue;
        const qreal radioAbanico = 13.0;
        for (std::size_t k = 0; k < indices.size(); ++k) {
            const qreal angulo = -PI / 2.0 + 2.0 * PI * static_cast<qreal>(k) / indices.size();
            centros[indices[k]] += QPointF(std::cos(angulo), std::sin(angulo)) * radioAbanico;
        }
    }
    // 3) Dibujo: disco blanco con aro del color del tipo + ícono PNG (letra como respaldo).
    m_centrosUnidades.clear();
    for (std::size_t i = 0; i < m_unidades.size(); ++i) {
        const auto& unidad = m_unidades[i];
        if (!unidad) continue;
        const QPointF centro = centros[i];
        m_centrosUnidades[unidad->getId()] = centro;
        if (unidad->getId() == m_unidadSeleccionada) {  // halo de selección
            p.setPen(QPen(QColor("#FFD000"), 3.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(centro, 16.0, 16.0);
        }

        const std::string tipo = unidad->getTipoUnidad();
        const QColor color = colorUnidad(tipo);

        // Sombra
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 60));
        p.drawEllipse(centro + QPointF(1.5, 1.5), 12.0, 12.0);

        const QPixmap& img = icono(QString::fromStdString(tipo).toLower());
        if (!img.isNull()) {
            p.setPen(QPen(color, 2.5));
            p.setBrush(Qt::white);
            p.drawEllipse(centro, 12.0, 12.0);
            p.drawPixmap(QRectF(centro.x() - 9.0, centro.y() - 9.0, 18.0, 18.0), img, img.rect());
            continue;
        }
        p.setPen(QPen(Qt::white, 2.0));
        p.setBrush(color);
        p.drawEllipse(centro, 8.0, 8.0);
        p.setPen(Qt::white);
        QFont f; f.setBold(true); f.setPixelSize(8);
        p.setFont(f);
        p.drawText(QRectF(centro.x() - 4.0, centro.y() - 4.0, 8.0, 8.0),
                   Qt::AlignCenter, QString::fromStdString(tipo).left(1));
    }
    p.restore();
}

void MapaWidget::avanzarAnimacion() {
    const qreal inc = 16.0 / m_duracionMovimientoMs;
    for (const auto& unidad : m_unidades) {
        if (!unidad) continue;
        const int id = unidad->getId();
        const int nodoActual = unidad->getNodoActual();
        auto it = m_animaciones.find(id);
        if (it == m_animaciones.end()) {
            m_animaciones.emplace(id, AnimacionUnidad{nodoActual, nodoActual, 1.0});
            continue;
        }
        auto& anim = it->second;
        if (nodoActual != anim.nodoHasta)
            anim = {anim.nodoHasta, nodoActual, 0.0};
        else if (anim.progreso < 1.0)
            anim.progreso = std::min(1.0, anim.progreso + inc);
    }
    actualizar();
}

void MapaWidget::dibujarPanelPrediccion(QPainter& p) {
    if (m_textoHora.isEmpty() && m_zonasRiesgo.empty()) return;
    p.save();
    QStringList lineas;
    lineas << (m_textoHora.isEmpty() ? QStringLiteral("Predicción de riesgo")
                                     : QStringLiteral("Hora simulada %1").arg(m_textoHora));
    if (!m_textoProxima.isEmpty()) lineas << QStringLiteral("Próxima franja: %1").arg(m_textoProxima);
    if (m_zonasRiesgo.empty()) {
        lineas << QStringLiteral("Riesgo: aún sin historial");
    } else {
        lineas << QStringLiteral("Zonas de mayor riesgo (círculos rojos):");
        for (std::size_t i = 0; i < m_zonasRiesgo.size(); ++i)
            lineas << QStringLiteral("  %1. %2 — %3 %")
                          .arg(i + 1)
                          .arg(QString::fromStdString(m_mapa.nombreZona(m_zonasRiesgo[i].nodo)))
                          .arg(m_zonasRiesgo[i].probabilidad * 100.0, 0, 'f', 0);
    }
    const QRectF limites(contentsRect());
    dibujarCaja(p, limites.topLeft() + QPointF(6, 4), lineas, QColor("#8F2525"));
    p.restore();
}

void MapaWidget::dibujarLeyenda(QPainter& p) {
    p.save();
    const QRectF limites(contentsRect());
    const qreal fila = 17.0, ancho = 250.0;
    const QRectF caja(limites.left() + 6, limites.bottom() - 30 - (5 * fila + 10), ancho, 5 * fila + 10);
    p.setPen(QPen(QColor(0, 0, 0, 40), 1));
    p.setBrush(QColor(255, 255, 255, 215));
    p.drawRoundedRect(caja, 4, 4);

    QFont negrita(QStringLiteral("Sans Serif"), 8);
    negrita.setBold(true);
    const QFont normal(QStringLiteral("Sans Serif"), 8);
    const auto texto = [&](qreal x, qreal y, const QString& s, bool titulo = false) {
        p.setFont(titulo ? negrita : normal);
        p.setPen(QColor("#17324D"));
        p.drawText(QRectF(x, y - fila / 2, 110, fila), Qt::AlignLeft | Qt::AlignVCenter, s);
    };
    const qreal x1 = caja.left() + 8, x2 = caja.left() + 128;
    qreal y = caja.top() + 5 + fila / 2;
    texto(x1, y, QStringLiteral("Incidentes"), true);
    texto(x2, y, QStringLiteral("Unidades"), true);

    const std::pair<TipoIncidente, QString> incidentes[] = {
        {TipoIncidente::INCENDIO, QStringLiteral("Incendio")},
        {TipoIncidente::ACCIDENTE, QStringLiteral("Accidente")},
        {TipoIncidente::ROBO, QStringLiteral("Robo")},
        {TipoIncidente::URGENCIA_MEDICA, QStringLiteral("Urgencia médica")}};
    const char* unidades[] = {"Ambulancia", "Bombero", "Serenazgo"};
    for (int i = 0; i < 4; ++i) {
        y += fila;
        const QPointF c(x1 + 7, y);
        QColor halo("#FF8C00");
        halo.setAlpha(120);
        p.setPen(QPen(QColor("#CC5500"), 1.2));
        p.setBrush(halo);
        p.drawEllipse(c, 7.0, 7.0);
        const QPixmap& img = icono(nombreIconoIncidente(incidentes[i].first));
        if (!img.isNull()) p.drawPixmap(QRectF(c.x() - 6, c.y() - 6, 12, 12), img, img.rect());
        texto(x1 + 18, y, incidentes[i].second);

        const QPointF cu(x2 + 7, y);
        if (i < 3) {
            p.setPen(QPen(colorUnidad(unidades[i]), 2.0));
            p.setBrush(Qt::white);
            p.drawEllipse(cu, 7.0, 7.0);
            const QPixmap& iu = icono(QString::fromLatin1(unidades[i]).toLower());
            if (!iu.isNull()) p.drawPixmap(QRectF(cu.x() - 5, cu.y() - 5, 10, 10), iu, iu.rect());
            texto(x2 + 18, y, QString::fromLatin1(unidades[i]));
        } else {
            QColor riesgo("#D84343");
            riesgo.setAlpha(70);
            p.setPen(QPen(QColor("#B83232"), 1.5));
            p.setBrush(riesgo);
            p.drawEllipse(cu, 7.0, 7.0);
            texto(x2 + 18, y, QStringLiteral("Zona de riesgo"));
        }
    }
    p.restore();
}

int MapaWidget::unidadEn(const QPointF& pixel) const {
    int elegida = -1;
    qreal menor = 14.0 * 14.0;  // radio del disco dibujado + margen
    for (const auto& [id, centro] : m_centrosUnidades) {
        const QPointF d = pixel - centro;
        const qreal dist2 = d.x() * d.x() + d.y() * d.y();
        if (dist2 < menor) { menor = dist2; elegida = id; }
    }
    return elegida;
}

void MapaWidget::dibujarSeleccion(QPainter& p) {
    if (m_unidadSeleccionada < 0) return;
    const auto it = std::find_if(m_unidades.begin(), m_unidades.end(), [this](const auto& u) {
        return u && u->getId() == m_unidadSeleccionada;
    });
    if (it == m_unidades.end()) { m_unidadSeleccionada = -1; return; }
    const auto& unidad = *it;
    const auto ruta = unidad->getRutaRestante();
    const QColor color = colorUnidad(unidad->getTipoUnidad());
    p.save();
    // Ruta que le falta recorrer (Dijkstra), punteada, con el destino marcado.
    if (ruta.size() > 1) {
        QPolygonF linea;
        const auto centro = m_centrosUnidades.find(unidad->getId());
        linea << (centro != m_centrosUnidades.end() ? centro->second : nodoAPixel(ruta.front()));
        for (std::size_t i = 1; i < ruta.size(); ++i) linea << nodoAPixel(ruta[i]);
        p.setPen(QPen(QColor(255, 255, 255, 220), 6.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(linea);
        p.setPen(QPen(color, 3.5, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(linea);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(color, 3.0));
        p.drawEllipse(linea.back(), 11.0, 11.0);
    }
    QStringList lineas;
    lineas << QStringLiteral("%1 · %2").arg(QString::fromStdString(unidad->getNombre()),
                                             QString::fromStdString(unidad->getTipoUnidad()));
    lineas << QStringLiteral("Estado: %1").arg(textoEstado(unidad->getEstadoNombre(), ruta.size() > 1));
    if (ruta.size() > 1)
        lineas << QStringLiteral("Destino: %1 (%2 tramos)")
                      .arg(QString::fromStdString(m_mapa.nombreZona(ruta.back())))
                      .arg(ruta.size() - 1);
    else
        lineas << QStringLiteral("En: %1").arg(QString::fromStdString(m_mapa.nombreZona(ruta.front())));
    lineas << QStringLiteral("Base: %1").arg(QString::fromStdString(m_mapa.nombreZona(unidad->getNodoBase())));
    lineas << QStringLiteral("Atendidos: %1 · uso %2 %")
                  .arg(unidad->getIncidentesAtendidos())
                  .arg(unidad->getPorcentajeUso(), 0, 'f', 0);
    lineas << QStringLiteral("Clic en otro lugar para cerrar");
    const QRectF limites(contentsRect());
    dibujarCaja(p, QPointF(limites.right() - 6, limites.top() + 4), lineas, color, true);
    p.restore();
}

int MapaWidget::nodoEn(const QPointF& pixel) const {
    int elegido = -1;
    qreal menor = 14.0;  // radio de tolerancia alrededor del círculo del distrito
    for (int id : m_mapa.grafo().nodos()) {
        const QPointF d = pixel - nodoAPixel(id);
        const qreal dist = std::sqrt(d.x() * d.x() + d.y() * d.y());
        if (dist < menor) { menor = dist; elegido = id; }
    }
    return elegido;
}

std::unique_ptr<QMenu> MapaWidget::crearMenuIncidente(int nodo) {
    // Sin padre: el unique_ptr es el único dueño. Con `this` como padre, Qt también lo borraría
    // al destruirse el mapa y quien guarde el menú más tiempo lo liberaría dos veces.
    auto menu = std::make_unique<QMenu>();
    auto* titulo = menu->addAction(QStringLiteral("Nuevo incidente en %1")
                                       .arg(QString::fromStdString(m_mapa.nombreZona(nodo))));
    titulo->setEnabled(false);
    menu->addSeparator();
    const std::pair<TipoIncidente, QString> tipos[] = {
        {TipoIncidente::INCENDIO, QStringLiteral("Incendio")},
        {TipoIncidente::ACCIDENTE, QStringLiteral("Accidente")},
        {TipoIncidente::ROBO, QStringLiteral("Robo")},
        {TipoIncidente::URGENCIA_MEDICA, QStringLiteral("Urgencia médica")}};
    const std::pair<PrioridadIncidente, QString> prioridades[] = {
        {PrioridadIncidente::CRITICA, QStringLiteral("Crítica")},
        {PrioridadIncidente::ALTA, QStringLiteral("Alta")},
        {PrioridadIncidente::MEDIA, QStringLiteral("Media")},
        {PrioridadIncidente::BAJA, QStringLiteral("Baja")}};
    for (const auto& [tipo, nombreTipo] : tipos) {
        auto* sub = menu->addMenu(QIcon(icono(nombreIconoIncidente(tipo))), nombreTipo);
        for (const auto& [prioridad, nombrePrioridad] : prioridades) {
            auto* accion = sub->addAction(nombrePrioridad);
            connect(accion, &QAction::triggered, this, [this, nodo, tipo = tipo, prioridad = prioridad] {
                emit incidenteSolicitado(nodo, static_cast<int>(tipo), static_cast<int>(prioridad));
            });
        }
    }
    return menu;
}

void MapaWidget::contextMenuEvent(QContextMenuEvent* event) {
    const int nodo = nodoEn(QPointF(event->pos()));
    if (nodo < 0) { event->ignore(); return; }
    crearMenuIncidente(nodo)->exec(event->globalPos());
}

