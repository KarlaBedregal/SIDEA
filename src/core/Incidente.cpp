#include "Incidente.h"
#include <algorithm>
#include <random>

Incidente::Incidente(int id, TipoIncidente tipo, int nodoUbicacion, PrioridadIncidente prioridad)
    : m_id(id), m_tipo(tipo), m_nodoUbicacion(nodoUbicacion), m_prioridad(prioridad) {}

int Incidente::getId() const { return m_id; }
TipoIncidente Incidente::getTipo() const { return m_tipo; }
int Incidente::getNodoUbicacion() const { return m_nodoUbicacion; }
PrioridadIncidente Incidente::getPrioridad() const { return m_prioridad; }
bool Incidente::estaAtendido() const { return m_atendido; }
void Incidente::marcarAtendido() { m_atendido = true; }

void Incidente::marcarRecepcion(long tick) {
    long sinRecepcion = -1;
    m_tickRecepcion.compare_exchange_strong(sinRecepcion, tick);  // solo la primera vez
}

void Incidente::marcarLlegada(long tick) {
    // Sin recepción registrada (p. ej. asignado a mano en un test) se cuenta desde la llegada.
    const long desde = m_tickRecepcion.load() < 0 ? tick : m_tickRecepcion.load();
    double sinLlegada = -1.0;
    m_tiempoRespuesta.compare_exchange_strong(sinLlegada, static_cast<double>(std::max(0L, tick - desde)));
}

double Incidente::tiempoRespuesta() const { return m_tiempoRespuesta.load(); }
long Incidente::tickRecepcion() const { return m_tickRecepcion.load(); }

std::string Incidente::tipoToString() const {
    switch (m_tipo) {
        case TipoIncidente::INCENDIO:       return "Incendio";
        case TipoIncidente::ACCIDENTE:      return "Accidente";
        case TipoIncidente::ROBO:           return "Robo";
        case TipoIncidente::URGENCIA_MEDICA: return "Urgencia médica";
    }
    return "Desconocido";
}

std::string Incidente::prioridadToString() const {
    switch (m_prioridad) {
        case PrioridadIncidente::BAJA:   return "Baja";
        case PrioridadIncidente::MEDIA:  return "Media";
        case PrioridadIncidente::ALTA:   return "Alta";
        case PrioridadIncidente::CRITICA: return "Crítica";
    }
    return "Desconocida";
}
