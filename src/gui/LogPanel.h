#pragma once
#include <functional>
#include <QWidget>
#include <QListWidget>

class LogPanel : public QWidget {
    Q_OBJECT
public:
    explicit LogPanel(QWidget* parent = nullptr);
    // Hora que se antepone a cada línea; por defecto la del sistema. MainWindow usa la simulada.
    void setFuenteHora(std::function<QString()> fuente) { m_fuenteHora = std::move(fuente); }

public slots:
    void agregarEvento(const QString& texto, const QString& tipo);

private:
    void configurarUI();
    QListWidget* m_lista = nullptr;
    static constexpr int MAX_ENTRADAS = 60;
    std::function<QString()> m_fuenteHora;
};
