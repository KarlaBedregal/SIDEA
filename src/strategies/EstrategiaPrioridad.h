#pragma once
#include "EstrategiaDespacho.h"
#include "graph/MapaArequipa.h"

// Decide según la prioridad del incidente (la central ya filtró las unidades compatibles):
//  - ALTA o CRÍTICA → la unidad libre más cercana (llegar rápido es lo que importa).
//  - BAJA o MEDIA   → la unidad libre con menos incidentes atendidos (empate: la más cercana),
//    para no gastar en casos leves a las unidades que más trabajan.
class EstrategiaPrioridad : public EstrategiaDespacho {
public:
    explicit EstrategiaPrioridad(const MapaArequipa& mapa = MapaArequipa::compartido());

    std::shared_ptr<Unidad> seleccionar(
        const std::vector<std::shared_ptr<Unidad>>& unidades,
        const Incidente& incidente) override;

    std::string nombre() const override { return "Mayor prioridad"; }

private:
    const MapaArequipa& m_mapa;
};
