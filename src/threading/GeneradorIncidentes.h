#pragma once
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <random>

class CentralDespacho;

class GeneradorIncidentes {
public:
    explicit GeneradorIncidentes(CentralDespacho& central,
                                  int intervaloMs = 2000,
                                  int nodoMax = 19,
                                  int limiteIncidentes = 0);
    ~GeneradorIncidentes();

    void iniciar();
    void pausar();
    void reanudar();
    void detener();
    bool estaActivo() const;
    bool estaPausado() const;
    int totalGenerados() const;
    // Cada incidente nace cada TICKS_POR_INCIDENTE ticks (MainWindow: intervalo = vel × 3).
    static constexpr int TICKS_POR_INCIDENTE = 3;

private:
    void bucleGeneracion();

    CentralDespacho& m_central;
    int m_intervaloMs;
    int m_nodoMax;
    int m_limiteIncidentes;
    std::thread m_hilo;
    std::atomic<bool> m_activo{false};
    std::atomic<bool> m_pausado{false};
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<int> m_contadorId{0};
    std::mt19937 m_rng{std::random_device{}()};  // solo lo usa el hilo generador
};
