#include "DialogoEscenario.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QSpinBox* crearSpin(int min, int max, const QString& nombreObjeto, const QString& sufijo = {}) {
    auto* sb = new QSpinBox;
    sb->setRange(min, max);
    sb->setObjectName(nombreObjeto);
    sb->setSuffix(sufijo);
    return sb;
}
}

DialogoEscenario::DialogoEscenario(const ConfiguracionEscenario& inicial, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(tr("Configurar escenario"));
    auto* layout = new QVBoxLayout(this);

    // Flota: cuántas unidades de cada tipo. Las bases se eligen solas (ver basesAutomaticas).
    auto* gbFlota = new QGroupBox(tr("Flota"));
    auto* fFlota = new QFormLayout(gbFlota);
    const int mn = ConfiguracionEscenario::MIN_POR_TIPO, mx = ConfiguracionEscenario::MAX_POR_TIPO;
    m_sbAmbulancias = crearSpin(mn, mx, "flotaAmbulancias");
    m_sbBomberos = crearSpin(mn, mx, "flotaBomberos");
    m_sbSerenazgos = crearSpin(mn, mx, "flotaSerenazgos");
    fFlota->addRow(tr("Ambulancias:"), m_sbAmbulancias);
    fFlota->addRow(tr("Bomberos:"), m_sbBomberos);
    fFlota->addRow(tr("Serenazgos:"), m_sbSerenazgos);
    auto* notaFlota = new QLabel(tr("Las bases extra van al distrito peor cubierto (más lejano por ruta)."));
    notaFlota->setWordWrap(true);
    notaFlota->setStyleSheet("color: #5b6b7a; font-size: 11px;");
    fFlota->addRow(notaFlota);

    // Demanda: ritmo de incidentes y cuánto se concentran en las zonas calientes de la franja.
    auto* gbDemanda = new QGroupBox(tr("Demanda"));
    auto* fDemanda = new QFormLayout(gbDemanda);
    m_sbTicks = crearSpin(1, 10, "ticksPorIncidente", tr(" ticks"));
    m_sbTicks->setToolTip(tr("Un incidente nuevo cada N ticks: 1 = ciudad muy cargada, 10 = tranquila."));
    m_sbZonas = crearSpin(0, 100, "porcentajeZonasCalientes", tr(" %"));
    m_sbZonas->setSingleStep(5);
    m_sbZonas->setToolTip(tr("Parte de los incidentes que cae en las 2 zonas calientes de la franja. "
                             "0 % = todo al azar (la predicción no tiene nada que aprender)."));
    fDemanda->addRow(tr("Incidente cada:"), m_sbTicks);
    fDemanda->addRow(tr("En zonas calientes:"), m_sbZonas);

    // Semilla: misma secuencia de incidentes en cada corrida.
    auto* gbSemilla = new QGroupBox(tr("Repetibilidad"));
    auto* fSemilla = new QFormLayout(gbSemilla);
    m_cbSemilla = new QCheckBox(tr("Usar semilla fija"));
    m_cbSemilla->setObjectName("semillaFija");
    m_sbSemilla = crearSpin(0, 999999, "semilla");
    fSemilla->addRow(m_cbSemilla, m_sbSemilla);
    connect(m_cbSemilla, &QCheckBox::toggled, m_sbSemilla, &QSpinBox::setEnabled);
    m_cbHistorial = new QCheckBox(tr("Conservar lo aprendido (historial de incidentes)"));
    m_cbHistorial->setObjectName("conservarHistorial");
    m_cbHistorial->setToolTip(tr("Desmárcalo para que la predicción empiece desde cero."));
    fSemilla->addRow(m_cbHistorial);

    auto* botones = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel |
                                         QDialogButtonBox::RestoreDefaults);
    botones->button(QDialogButtonBox::Ok)->setText(tr("Aplicar y reiniciar"));
    botones->button(QDialogButtonBox::Cancel)->setText(tr("Cancelar"));
    botones->button(QDialogButtonBox::RestoreDefaults)->setText(tr("Valores por defecto"));
    connect(botones, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(botones, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(botones->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
            [this] { restablecerValores(ConfiguracionEscenario{}); });

    layout->addWidget(gbFlota);
    layout->addWidget(gbDemanda);
    layout->addWidget(gbSemilla);
    layout->addWidget(new QLabel(tr("Al aplicar se reinicia la simulación desde las 06:00.")));
    layout->addWidget(botones);

    restablecerValores(inicial);
}

void DialogoEscenario::restablecerValores(const ConfiguracionEscenario& config) {
    m_sbAmbulancias->setValue(config.ambulancias);
    m_sbBomberos->setValue(config.bomberos);
    m_sbSerenazgos->setValue(config.serenazgos);
    m_sbTicks->setValue(config.demanda.ticksPorIncidente);
    m_sbZonas->setValue(static_cast<int>(config.demanda.probZonaCaliente * 100.0 + 0.5));
    m_cbSemilla->setChecked(config.demanda.semilla.has_value());
    m_sbSemilla->setValue(static_cast<int>(config.demanda.semilla.value_or(2026)));
    m_sbSemilla->setEnabled(config.demanda.semilla.has_value());
    m_cbHistorial->setChecked(config.conservarHistorial);
}

ConfiguracionEscenario DialogoEscenario::configuracion() const {
    ConfiguracionEscenario c;
    c.ambulancias = m_sbAmbulancias->value();
    c.bomberos = m_sbBomberos->value();
    c.serenazgos = m_sbSerenazgos->value();
    c.demanda.ticksPorIncidente = m_sbTicks->value();
    c.demanda.probZonaCaliente = m_sbZonas->value() / 100.0;
    if (m_cbSemilla->isChecked()) c.demanda.semilla = static_cast<std::uint32_t>(m_sbSemilla->value());
    c.conservarHistorial = m_cbHistorial->isChecked();
    return c;
}
