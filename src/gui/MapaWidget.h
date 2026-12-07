#pragma once
#include <QPixmap>
#include <QHash>
#include <QRectF>
#include <QWidget>
#include <memory>
#include <unordered_map>
#include <vector>
#include "prediction/ModeloPrediccion.h"

class MapaArequipa;
class Unidad;
class Incidente;
class QMouseEvent;
class QWheelEvent;
class QPaintEvent;
class QPainter;
class QPointF;
class QTimer;

class QMenu;

class MapaWidget : public QWidget {
    Q_OBJECT

public:
    explicit MapaWidget(const MapaArequipa& mapa, QWidget* parent = nullptr);

    void setUnidades(const std::vector<std::shared_ptr<Unidad>>& unidades);
    void setIncidentes(const std::vector<std::shared_ptr<Incidente>>& incidentes);
    void setZonasRiesgo(const std::vector<PrediccionZona>& zonas);
    // proxima: texto de la próxima franja, p. ej. "noche a las 18:00".
    void setHoraSimulada(int hora, const QString& franja, const QString& proxima = {});
    void cargarMapaFondo(const QString& ruta, double latNW, double lonNW, double latSE, double lonSE);
    void setDuracionMovimiento(int ms);
    void actualizar();

    // Vista dinámica: rueda = zoom anclado al cursor, arrastrar = mover, doble clic = restablecer.
    qreal zoom() const { return m_zoom; }
    QPointF desplazamiento() const { return m_pan; }
    void restablecerVista();

    // Unidad seleccionada con clic (su ruta y datos se muestran en el mapa); -1 = ninguna.
    int unidadSeleccionada() const { return m_unidadSeleccionada; }
    QPointF pixelDeNodo(int nodo) const { return nodoAPixel(nodo); }  // para tests y ayudas
    int nodoEn(const QPointF& pixel) const;  // distrito dibujado bajo ese píxel, o -1

    // Menú del clic derecho sobre un distrito: tipo → prioridad. Cada opción emite
    // incidenteSolicitado; el mapa no crea el incidente (eso lo decide MainWindow).
    // El menú no tiene padre Qt: lo posee solo el unique_ptr devuelto.
    std::unique_ptr<QMenu> crearMenuIncidente(int nodo);

    static constexpr qreal ZOOM_MIN = 1.0;
    static constexpr qreal ZOOM_MAX = 4.0;  // más allá se pixela la imagen de fondo

signals:
    // tipo y prioridad son los valores de TipoIncidente / PrioridadIncidente.
    void incidenteSolicitado(int nodo, int tipo, int prioridad);

protected:
    void paintEvent(QPaintEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    QSize sizeHint() const override;

private:
    struct AnimacionUnidad {
        int nodoDesde;
        int nodoHasta;
        qreal progreso;
    };

    void dibujarFondo(QPainter& p);
    void dibujarGrafo(QPainter& p);
    void dibujarUnidades(QPainter& p);
    void dibujarIncidentes(QPainter& p);
    void dibujarAyudaVista(QPainter& p);
    void dibujarPanelPrediccion(QPainter& p);  // hora, franja y top-3 zonas con %
    void dibujarLeyenda(QPainter& p);          // qué significa cada ícono y color
    void dibujarSeleccion(QPainter& p);        // ruta restante + ficha de la unidad elegida
    int unidadEn(const QPointF& pixel) const;  // id de la unidad dibujada bajo ese píxel, o -1
    void avanzarAnimacion();
    void limitarDesplazamiento();
    QPointF nodoAPixel(int nodo) const;
    // Ícono PNG de :/icons/<nombre>.png, cargado una sola vez (caché).
    const QPixmap& icono(const QString& nombre) const;
    struct Transform { qreal escala, cx, cy; QRectF area; QPointF pan; };
    Transform calcTransform() const;
    // Coordenadas del grafo (x,y de MapaArequipa) → píxeles del widget, con zoom y desplazamiento.
    static QPointF grafoAPixel(const QPointF& punto, const Transform& t);

    const MapaArequipa& m_mapa;
    std::vector<std::shared_ptr<Unidad>> m_unidades;
    std::vector<std::shared_ptr<Incidente>> m_incidentes;
    std::vector<PrediccionZona> m_zonasRiesgo;
    QString m_textoHora;  // "08:00 · mañana"
    QString m_textoProxima;  // "tarde a las 12:00"
    int m_unidadSeleccionada = -1;
    QPointF m_inicioClic;  // para distinguir un clic de un arrastre
    mutable std::unordered_map<int, QPointF> m_centrosUnidades;  // última posición dibujada
    std::unordered_map<int, AnimacionUnidad> m_animaciones;
    QTimer* m_timerAnimacion = nullptr;
    int m_nodoSobrevolado = -1;
    int m_duracionMovimientoMs = 200;
    qreal m_zoom = 1.0;
    QPointF m_pan{0.0, 0.0};          // desplazamiento en píxeles
    bool m_arrastrando = false;
    QPointF m_ultimoArrastre;

    mutable QHash<QString, QPixmap> m_iconos;
    QPixmap m_mapaFondo;
    QRectF  m_bboxFondo;   // en coordenadas del grafo (x,y)
};
