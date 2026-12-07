#pragma once
#include <string>
#include <atomic>
#include <chrono>

enum class TipoIncidente { INCENDIO, ACCIDENTE, ROBO, URGENCIA_MEDICA };
enum class PrioridadIncidente { BAJA = 1, MEDIA = 2, ALTA = 3, CRITICA = 4 };

class Incidente {
public:
    Incidente(int id, TipoIncidente tipo, int nodoUbicacion, PrioridadIncidente prioridad);

    int getId() const;
    TipoIncidente getTipo() const;
    int getNodoUbicacion() const;
    PrioridadIncidente getPrioridad() const;
    bool estaAtendido() const;
    void marcarAtendido();
    // Tiempo de respuesta en TICKS del reloj simulado (CentralDespacho::ticksSimulados):
    // la central marca la recepción y la unidad la llegada. No depende de la velocidad
    // elegida ni cuenta el tiempo en pausa. -1 mientras ninguna unidad haya llegado.
    void marcarRecepcion(long tick);
    void marcarLlegada(long tick);
    double tiempoRespuesta() const;
    long tickRecepcion() const;  // -1 si la central aún no lo recibió
    std::string tipoToString() const;
    std::string prioridadToString() const;

private:
    int m_id;
    TipoIncidente m_tipo;
    int m_nodoUbicacion;
    PrioridadIncidente m_prioridad;
    std::atomic<bool> m_atendido{false};
    std::atomic<long> m_tickRecepcion{-1};
    std::atomic<double> m_tiempoRespuesta{-1.0};
};
