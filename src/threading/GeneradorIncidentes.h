#pragma once
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <random>
#include "PatronDemanda.h"

class CentralDespacho;

class GeneradorIncidentes {
public:
    explicit GeneradorIncidentes(CentralDespacho& central,
                                  int intervaloMs = 2000,
                                  int nodoMax = 19,
                                  int limiteIncidentes = 0,
                                  ParametrosDemanda demanda = {});
    ~GeneradorIncidentes();

    void iniciar();
    void pausar();
    void reanudar();
    void detener();
    bool estaActivo() const;
    bool estaPausado() const;
    int totalGenerados() const;
    // Por defecto un incidente nace cada TICKS_POR_INCIDENTE ticks; el intervalo que recibe
    // el constructor dura demanda.ticksPorIncidente ticks (MainWindow: intervalo = vel × ticks).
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
    ParametrosDemanda m_demanda;
    std::mt19937 m_rng;  // solo lo usa el hilo generador; semilla fija o aleatoria
};
