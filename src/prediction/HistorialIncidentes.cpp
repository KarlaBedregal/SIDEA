#include "HistorialIncidentes.h"
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <ctime>
#include <sstream>

namespace {
// Conversión a UTC portable: gmtime_r es POSIX y no existe en el runtime de Windows,
// donde la equivalente thread-safe es gmtime_s (con los argumentos invertidos).
std::tm aUtc(std::time_t tiempo) {
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &tiempo);
#else
    gmtime_r(&tiempo, &utc);
#endif
    return utc;
}

// Inverso de aUtc: _mkgmtime en Windows, timegm en POSIX.
std::time_t desdeUtc(std::tm utc) {
#ifdef _WIN32
    return _mkgmtime(&utc);
#else
    return timegm(&utc);
#endif
}
}

HistorialIncidentes::HistorialIncidentes(std::size_t capacidad)
    : m_capacidad(capacidad) {
    if (m_capacidad == 0) throw std::invalid_argument("La capacidad debe ser mayor que cero");
}

void HistorialIncidentes::registrar(int nodo, TipoIncidente tipo, int hora) {
    std::lock_guard<std::mutex> lock(m_mutex);
    agregarSinBloqueo({nodo, tipo, hora, std::chrono::system_clock::now()});
}

void HistorialIncidentes::agregarSinBloqueo(const RegistroHistorial& registro) {
    m_registros.push_back(registro);
    m_frecuenciaNodo[registro.nodo]++;
    if (m_registros.size() > m_capacidad) {
        const int nodoAntiguo = m_registros.front().nodo;
        m_registros.erase(m_registros.begin());
        auto it = m_frecuenciaNodo.find(nodoAntiguo);
        if (it != m_frecuenciaNodo.end() && --it->second == 0)
            m_frecuenciaNodo.erase(it);
    }
}

int HistorialIncidentes::frecuenciaPorZona(int nodo) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_frecuenciaNodo.find(nodo);
    return (it != m_frecuenciaNodo.end()) ? it->second : 0;
}

int HistorialIncidentes::frecuenciaPorHora(int nodo, int hora) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    int count = 0;
    for (const auto& r : m_registros)
        if (r.nodo == nodo && r.hora == hora) count++;
    return count;
}

std::vector<RegistroHistorial> HistorialIncidentes::todos() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_registros;
}

std::size_t HistorialIncidentes::capacidad() const { return m_capacidad; }

void HistorialIncidentes::limpiar() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_registros.clear();
    m_frecuenciaNodo.clear();
}

void HistorialIncidentes::exportarCSV(const std::string& ruta) const {
    const auto registros = todos();
    std::ofstream f(ruta);
    if (!f) throw std::runtime_error("No se pudo abrir el archivo CSV");
    f << "timestamp,nodo,tipo,hora\n";
    for (const auto& r : registros) {
        const std::tm utc = aUtc(std::chrono::system_clock::to_time_t(r.timestamp));
        f << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ") << ','
          << r.nodo << ',' << static_cast<int>(r.tipo) << ',' << r.hora << '\n';
    }
}

std::size_t HistorialIncidentes::importarCSV(const std::string& ruta) {
    std::ifstream f(ruta);
    if (!f) return 0;
    std::vector<RegistroHistorial> leidos;
    std::string linea;
    while (std::getline(f, linea)) {
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        std::istringstream campos(linea);
        std::string fecha, nodo, tipo, hora;
        if (!std::getline(campos, fecha, ',') || !std::getline(campos, nodo, ',') ||
            !std::getline(campos, tipo, ',') || !std::getline(campos, hora))
            continue;  // cabecera o línea incompleta
        try {
            std::size_t usados = 0;
            const int n = std::stoi(nodo, &usados);
            if (usados != nodo.size()) continue;
            const int t = std::stoi(tipo, &usados);
            if (usados != tipo.size()) continue;
            const int h = std::stoi(hora, &usados);
            if (usados != hora.size() || n < 0 || t < 0 || t > 3 || h < 0 || h > 23) continue;
            std::tm utc{};
            std::istringstream(fecha) >> std::get_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
            const auto instante = utc.tm_year > 0 ? std::chrono::system_clock::from_time_t(desdeUtc(utc))
                                                  : std::chrono::system_clock::now();
            leidos.push_back({n, static_cast<TipoIncidente>(t), h, instante});
        } catch (const std::exception&) {
            continue;  // número inválido: se ignora la línea
        }
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& r : leidos) agregarSinBloqueo(r);
    return leidos.size();
}

