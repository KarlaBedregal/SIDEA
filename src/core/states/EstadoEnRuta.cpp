#include "EstadoEnRuta.h"
#include "EstadoAtendiendo.h"
#include "core/Unidad.h"
#include "core/Incidente.h"
#include "core/CentralDespacho.h"

void EstadoEnRuta::manejar(Unidad& unidad) {
    if (!unidad.m_incidenteActual || !unidad.avanzarEnRuta()) return;
    unidad.m_incidenteActual->marcarLlegada(CentralDespacho::instancia().ticksSimulados());
    // Duración simulada: baja=4, media=3, alta=2 y crítica=1 tick de atención.
    unidad.m_ticksAtencionRestantes =
        5 - static_cast<int>(unidad.m_incidenteActual->getPrioridad());
    unidad.cambiarEstado(std::make_unique<EstadoAtendiendo>());
}
