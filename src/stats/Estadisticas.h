#pragma once
#include <vector>
#include <string>
#include <unordered_map>
#include <utility>

struct EstadisticaUnidad {
    std::string nombre;
    std::string tipo;
    int incidentesAtendidos;
    double porcentajeUso;
    std::string estado = "Libre";  // Libre / EnRuta / Atendiendo / Regresando (patrón State)
};

class Estadisticas {
public:
    void registrarTiempoRespuesta(double ticks);  // ticks del reloj simulado
    // Igual que registrarTiempoRespuesta, recordando en qué tick se recibió el incidente.
    void registrarRespuesta(long tickRecepcion, double ticks);
    void registrarIncidenteAtendido();
    void registrarIncidentePendiente();
    void agregarDatosUnidad(EstadisticaUnidad datos);
    void reset();

    double tiempoPromedioRespuesta() const;
    int totalAtendidos() const;
    int totalPendientes() const;
    const std::vector<EstadisticaUnidad>& datosUnidades() const;
    // (hora simulada desde el inicio, respuesta media de los incidentes recibidos en esa hora),
    // ordenado por hora; solo horas con datos.
    std::vector<std::pair<int, double>> respuestaMediaPorHora(int ticksPorHora) const;

private:
    std::vector<double> m_tiemposRespuesta;
    std::vector<std::pair<long, double>> m_respuestasConTick;
    int m_atendidos = 0;
    int m_pendientes = 0;
    std::vector<EstadisticaUnidad> m_unidades;
};
