#pragma once
#include <QDialog>
#include "core/ConfiguracionEscenario.h"

class QSpinBox;
class QCheckBox;

// "Configurar escenario…": flota, demanda y semilla (Fase B2–B4).
// Solo edita una ConfiguracionEscenario; MainWindow decide aplicarla y reiniciar.
class DialogoEscenario : public QDialog {
    Q_OBJECT

public:
    explicit DialogoEscenario(const ConfiguracionEscenario& inicial, QWidget* parent = nullptr);
    ConfiguracionEscenario configuracion() const;

private:
    void restablecerValores(const ConfiguracionEscenario& config);

    QSpinBox* m_sbAmbulancias = nullptr;
    QSpinBox* m_sbBomberos = nullptr;
    QSpinBox* m_sbSerenazgos = nullptr;
    QSpinBox* m_sbTicks = nullptr;
    QSpinBox* m_sbZonas = nullptr;   // % en zonas calientes
    QCheckBox* m_cbSemilla = nullptr;
    QSpinBox* m_sbSemilla = nullptr;
    QCheckBox* m_cbHistorial = nullptr;
};
