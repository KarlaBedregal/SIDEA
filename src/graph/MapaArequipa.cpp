#include "MapaArequipa.h"
#include <cmath>

MapaArequipa::MapaArequipa() { construir(); }

const Grafo<DatosVia>& MapaArequipa::grafo() const { return m_grafo; }
int MapaArequipa::totalNodos() const { return m_grafo.totalNodos(); }

PosicionNodo MapaArequipa::posicion(int nodo) const {
    auto it = m_posiciones.find(nodo);
    if (it == m_posiciones.end()) return {0.f, 0.f, "?"};
    return it->second;
}

std::string MapaArequipa::nombreZona(int nodo) const {
    return posicion(nodo).zona;
}

// Web Mercator (la proyección de las teselas de OpenStreetMap). Se centra en Arequipa y se
// escala a unidades cómodas; MapaWidget usa esta MISMA función para ubicar la imagen de fondo,
// por eso nodos y mapa coinciden al píxel.
const MapaArequipa& MapaArequipa::compartido() {
    static const MapaArequipa mapa;
    return mapa;
}

PosicionNodo MapaArequipa::proyectar(double lat, double lon) {
    constexpr double PI = 3.14159265358979323846;
    constexpr double LAT_REF = -16.40, LON_REF = -71.54, ESCALA = 100000.0;
    const auto rad = [](double grados) { return grados * PI / 180.0; };
    const auto mercY = [&](double la) { return std::log(std::tan(PI / 4.0 + rad(la) / 2.0)); };
    return { static_cast<float>((rad(lon) - rad(LON_REF)) * ESCALA),
             static_cast<float>((mercY(LAT_REF) - mercY(lat)) * ESCALA),  // norte hacia arriba
             "" };
}

void MapaArequipa::construir() {
    // 20 distritos de Arequipa con coordenadas reales (OSM Nominatim, verificadas contra las
    // etiquetas del mapa OSM). Cerro Colorado = La Libertad (su capital). Los centroides se usan
    // donde OSM no tiene punto de poblado: Mollebaya, Uchumayo y Yarabamba.
    struct Zona { int id; double lat, lon; const char* nombre; };
    const Zona zonas[] = {
        { 0, -16.39883, -71.53697, "Centro Histórico"},
        { 1, -16.39419, -71.52233, "Miraflores"},
        { 2, -16.38151, -71.54560, "Cayma"},
        { 3, -16.37664, -71.56031, "Cerro Colorado"},
        { 4, -16.38704, -71.54226, "Yanahuara"},
        { 5, -16.36920, -71.52796, "Alto Selva Alegre"},
        { 6, -16.43196, -71.50355, "Paucarpata"},
        { 7, -16.40560, -71.50721, "Mariano Melgar"},
        { 8, -16.44709, -71.55260, "Jacobo Hunter"},
        { 9, -16.42773, -71.52381, "José Luis Bustamante"},
        {10, -16.42457, -71.56661, "Sachaca"},
        {11, -16.44973, -71.59141, "Tiabaya"},
        {12, -16.46742, -71.52880, "Socabaya"},
        {13, -16.45690, -71.49454, "Sabandía"},
        {14, -16.46870, -71.48412, "Characato"},
        {15, -16.48651, -71.46637, "Mollebaya"},
        {16, -16.42517, -71.67271, "Uchumayo"},
        {17, -16.25288, -71.68138, "Yura"},
        {18, -16.40251, -71.39269, "Chiguata"},
        {19, -16.54694, -71.47521, "Yarabamba"},
    };
    for (const auto& z : zonas) {
        m_grafo.agregarNodo(z.id);
        auto pos = proyectar(z.lat, z.lon);
        pos.zona = z.nombre;
        m_posiciones[z.id] = pos;
    }

    // Conexiones viales principales (aristas bidireccionales con distancias proporcionales en km)
    // Conexiones desde Centro Histórico
    m_grafo.agregarAristaBidireccional(0, 4, 1.8, {"Puente Grau"});
    m_grafo.agregarAristaBidireccional(0, 1, 2.2, {"Av. Goyeneche"});
    m_grafo.agregarAristaBidireccional(0, 5, 3.2, {"Av. Arequipa"});
    m_grafo.agregarAristaBidireccional(0, 9, 2.5, {"Av. Dolores"});
    m_grafo.agregarAristaBidireccional(0, 6, 3.8, {"Av. Mariscal Castilla"});
    m_grafo.agregarAristaBidireccional(0, 8, 3.5, {"Av. Alfonso Ugarte"});
    m_grafo.agregarAristaBidireccional(0, 10, 3.4, {"Av. Fernandini"});

    // Sector Noroeste: Yanahuara, Cayma, Cerro Colorado, Yura
    m_grafo.agregarAristaBidireccional(4, 2, 1.9, {"Av. Ejército"});
    m_grafo.agregarAristaBidireccional(4, 10, 2.8, {"Av. Metropolitana"});
    m_grafo.agregarAristaBidireccional(2, 3, 3.5, {"Av. Aviación"});
    m_grafo.agregarAristaBidireccional(2, 5, 2.5, {"Puente Chilina"});
    m_grafo.agregarAristaBidireccional(3, 17, 7.5, {"Carretera a Yura"});
    m_grafo.agregarAristaBidireccional(3, 10, 5.5, {"Vía de Evitamiento"});
    m_grafo.agregarAristaBidireccional(3, 16, 9.0, {"Vía Evitamiento Oeste"});

    // Sector Este / Noreste: Alto Selva Alegre, Miraflores, Mariano Melgar, Chiguata
    m_grafo.agregarAristaBidireccional(5, 1, 2.3, {"Av. Las Torres"});
    m_grafo.agregarAristaBidireccional(1, 7, 2.0, {"Av. Sepúlveda"});
    m_grafo.agregarAristaBidireccional(7, 6, 2.6, {"Av. Simón Bolívar"});
    m_grafo.agregarAristaBidireccional(7, 18, 6.2, {"Carretera Arequipa-Chiguata"});

    // Sector Sureste: Paucarpata, José Luis Bustamante, Sabandía, Characato, Mollebaya
    m_grafo.agregarAristaBidireccional(6, 9, 2.4, {"Av. Los Incas"});
    m_grafo.agregarAristaBidireccional(6, 13, 3.0, {"Carretera Sabandía"});
    m_grafo.agregarAristaBidireccional(13, 18, 5.8, {"Vía Paisajista Este"});
    m_grafo.agregarAristaBidireccional(13, 14, 2.8, {"Av. Characato"});
    m_grafo.agregarAristaBidireccional(14, 15, 3.1, {"Carretera Mollebaya"});

    // Sector Sur: José Luis Bustamante, Socabaya, Yarabamba
    m_grafo.agregarAristaBidireccional(9, 12, 2.8, {"Av. Salaverry"});
    m_grafo.agregarAristaBidireccional(9, 8, 3.0, {"Av. Las Peñas"});
    m_grafo.agregarAristaBidireccional(12, 13, 3.5, {"Av. Paisajista"});
    m_grafo.agregarAristaBidireccional(12, 19, 4.5, {"Carretera Yarabamba"});
    m_grafo.agregarAristaBidireccional(15, 19, 4.8, {"Vía Quequeña-Yarabamba"});

    // Sector Suroeste: Jacobo Hunter, Sachaca, Tiabaya, Uchumayo
    m_grafo.agregarAristaBidireccional(8, 10, 2.2, {"Puente Huasacache"});
    m_grafo.agregarAristaBidireccional(8, 11, 3.8, {"Av. Huasacache-Tiabaya"});
    m_grafo.agregarAristaBidireccional(8, 12, 4.0, {"Av. San Jerónimo"});
    m_grafo.agregarAristaBidireccional(10, 11, 2.7, {"Av. Arancota"});
    m_grafo.agregarAristaBidireccional(10, 16, 5.2, {"Variante de Uchumayo"});
    m_grafo.agregarAristaBidireccional(11, 16, 3.6, {"Carretera Congata-Uchumayo"});
}
