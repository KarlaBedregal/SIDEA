# Validación de S3-B2 y S3-B6

Comprobado el 25 de noviembre de 2026 en Windows, con Qt 6.12.0 y MinGW GCC 13.1.0.

- Aplicación `SIDEA`, tests y utilidades de capturas/comparación compilados y enlazados.
- `resources.qrc` procesado por `rcc`; los siete PNG se cargan desde `:/icons/` y tienen 32×32 píxeles.
- **66 pruebas del núcleo y 4 de GUI aprobadas**. Incluyen recorrido preventivo por aristas, reserva e interrupción por emergencia, prioridad de pendientes, desactivación, reubicación al liberarse, métricas por modo, reinicio y cambios del toggle con hilos activos. En GUI se verifican los recursos, el render/ocultación de incidentes, la interpolación y los controles de inicio/pausa/reanudación/reinicio.
- Los tres `.puml` pasan `-checkonly` y generan SVG con PlantUML 1.2026.10. Los SVG incluidos corresponden a las fuentes finales.
- Capturas reales de widgets Qt revisadas en `docs/capturas/`, generadas por `SIDEA_capturas` con fuente Arial explícita en modo offscreen.
- `SIDEA_comparar` completa 24/24 incidentes en cada una de seis ejecuciones independientes. El CSV y la tabla del README coinciden.

## Notas de entorno

- En Windows, MinGW Make falla con rutas que contienen espacios o tildes. `tools/verificar_cmake.ps1` copia las fuentes a una carpeta temporal sin esos caracteres, configura y compila con CMake, ejecuta CTest, el comparador y las capturas, y deja un registro en `build/verificacion-cmake-*.log`. Alternativa directa: generar con Ninja (ver README).
- El CI (`.github/workflows/ci.yml`) compila aplicación, tests de GUI y utilidades con CMake en Ubuntu en cada pull request a `develop` y `main`.

## Actualización — 7 de diciembre de 2026

Revisión final en Windows con Qt 6.12.1 y MinGW GCC 15.1 (Ninja y `tools/verificar_cmake.ps1`): **87 pruebas aprobadas** (82 de lógica + 5 de GUI; 83 entradas en CTest). Cambios desde S3: compilación portable en Windows (`gmtime_r`), historial sin duplicados, reubicación repartida por zona y tipo, pausa real de las unidades, estadísticas de respuesta y % de uso, mapa georreferenciado (Web Mercator) con íconos, zoom y desplazamiento, predicción horaria (reloj simulado y patrón de demanda por franja), tiempo de respuesta en ticks, EstrategiaPrioridad redefinida, mapa compartido y `puedeAtender` polimórfico. `SIDEA_comparar --franjas` (20 semillas): la predicción reduce la respuesta media 6–9 %. Ver el historial de commits de la rama `fix/revision-final`.

**Fases A, B y 6 (mismo día):** vista explicativa (leyenda, panel de predicción con %, log detallado con hora simulada, columna Estado, selección de unidad con su ruta, gráfico de respuesta por hora) y entrada personalizable (incidente con clic derecho, flota 1–6 por tipo con bases por k-centro, ritmo y % de demanda, semilla fija, historial persistente). Total: **102 pruebas** (92 de lógica + 10 de GUI; 93 entradas en CTest), `verificar_cmake.ps1` correcta. Prueba de la app real en Windows (plataforma `windows`, hilos reales, conducida por un programa): 24/24 puntos del checklist; encontró y se corrigió una doble liberación del menú contextual.
