# SIDEA — Sistema Inteligente de Despacho de Emergencias de Arequipa

Simulador de despacho de emergencias para la ciudad de Arequipa. Gestiona ambulancias, bomberos y serenazgo en tiempo real sobre un grafo de 20 zonas, con tres estrategias de asignación intercambiables, predicción de zonas de riesgo y visualización animada.

Desarrollado en C++17 + Qt6 como proyecto de curso — Tecnología de Objetos, UNSA 2026-B.

**Repositorio:** [github.com/KarlaBedregal/SIDEA](https://github.com/KarlaBedregal/SIDEA)

---

## Qué hace el sistema

SIDEA simula la central de despacho de emergencias de Arequipa. Cuando llega un incidente (urgencia médica, incendio, accidente o robo), la central selecciona automáticamente la unidad más adecuada según la estrategia activa, la envía por la ruta óptima calculada con Dijkstra, y la unidad regresa a su base al terminar. Todo ocurre en hilos concurrentes; la interfaz se actualiza en tiempo real sin bloquear la lógica de despacho.

**Entradas**
- Incidentes generados por la ciudad simulada según la hora (`PatronDemanda`), o creados a mano con clic derecho.
- La estrategia de despacho y la reubicación preventiva.
- La configuración del escenario: flota, ritmo de incidentes, % en zonas calientes y semilla.
- El historial guardado de sesiones anteriores.

**Salidas**
- Mapa animado con rutas, zonas de riesgo y panel de predicción.
- Log de eventos.
- Estadísticas (respuesta media en ticks, % de uso, respuesta por hora) y resumen exportable `.txt`.
- `historial.csv` y CSV comparativos (`SIDEA_comparar`).

---

## Cómo usar

1. Compila y ejecuta el proyecto (ver sección **Compilar**). En la ventana principal verás el mapa de Arequipa con los 20 nodos y las ocho unidades en sus bases (la flota es configurable, ver punto 8).
2. Elige la estrategia de despacho: **Más Cercana**, **Prioridad** o **Balance de Carga**.
3. Ajusta la velocidad del tick (100–5000 ms) y pulsa **Iniciar**. Se genera un incidente nuevo cada tres ticks (configurable, ver punto 8). Las unidades salen animadas hacia el nodo del incidente. Arriba a la izquierda del mapa, el **panel de predicción** muestra la hora simulada (10 ticks = 1 hora; el día empieza a las 06:00), la próxima franja y las **3 zonas de mayor riesgo con su %** (porcentaje del riesgo total de los 20 distritos a esa hora). Abajo a la izquierda, una **leyenda** explica íconos y colores. El **log** usa la hora simulada y describe cada evento en lenguaje natural (p. ej. `Despacho: AMB-02 → Yura — Urgencia médica, Crítica`) y avisa cada cambio de franja.
4. **Pausar** detiene la generación y el movimiento conservando el estado. **Reanudar** continúa. **Detener** limpia los hilos pero conserva el escenario. **Nuevo escenario** reinicia la simulación (reloj a las 06:00, unidades en sus bases, cola vacía) pero **conserva el historial aprendido** por la predicción.
5. Activa **Reubicación preventiva** para cubrir las dos zonas de mayor riesgo histórico: a cada una se envía, como máximo, la unidad libre más cercana de cada tipo (ambulancia, bombero, serenazgo); las demás permanecen en su base para no dejar la ciudad sin cobertura. El despacho de un incidente tiene prioridad sobre la reubicación.
6. El mapa es interactivo: **rueda del mouse** para acercar/alejar (hasta 4×, anclado al cursor), **arrastrar** para moverse cuando hay zoom y **doble clic** para volver a la vista completa. Al pasar el mouse sobre un nodo se muestra el nombre de la zona. **Clic sobre una unidad** la resalta, dibuja punteada la **ruta de Dijkstra que le falta recorrer** y muestra una ficha (estado, destino, base, atendidos, % de uso); clic en un lugar vacío la cierra. **Clic derecho sobre un distrito** abre un menú para crear un incidente a mano (tipo → prioridad): entra a la misma cola que los generados y se despacha con la estrategia activa; si la simulación no está corriendo, queda pendiente en el mapa hasta iniciarla.
7. El panel de estadísticas muestra el tiempo promedio de respuesta **en ticks** (desde que la central recibe el incidente hasta que llega la unidad; no depende de la velocidad y la pausa no cuenta), los incidentes atendidos y pendientes y, en la pestaña **Unidades**, el **estado** de cada unidad con color (Libre, En ruta, Atendiendo, Regresando), los atendidos y el **% de uso** (porcentaje de ticks en que estuvo ocupada). La pestaña **Respuesta** grafica la respuesta media por hora simulada, para ver si mejora a medida que el modelo aprende. **Exportar resumen** guarda esos datos en un `.txt`. La comparación entre estrategias se obtiene con `SIDEA_comparar` (ver más abajo).
8. **Configurar escenario…** (junto a *Nuevo escenario*) abre la entrada personalizable. Al aplicar, la simulación se reinicia con esos valores:
   - **Flota:** de 1 a 6 ambulancias, bomberos y serenazgos. Las primeras unidades de cada tipo usan las bases originales; cada unidad extra se ubica en el distrito **más lejano por ruta de todas las bases de su tipo** (algoritmo voraz de k-centro con Dijkstra). Así cubre primero la zona peor atendida: con 5 ambulancias, las extras van a Yura y Mollebaya.
   - **Demanda:** un incidente cada 1–10 ticks y el **% que cae en las zonas calientes** de la franja (0 % = todo al azar, la predicción no tiene qué aprender; 100 % = solo zonas calientes).
   - **Semilla fija:** con la misma semilla se repite **la misma secuencia de incidentes** (tipo, distrito y prioridad). El despacho exacto puede variar un poco porque los hilos no se ejecutan siempre con el mismo timing.
   - **Conservar lo aprendido:** desmárcalo para que la predicción empiece desde cero.
9. **Historial persistente:** al cerrar la app, el historial de incidentes (máx. 1000, los más recientes) se guarda en `historial.csv` dentro de la carpeta de datos del usuario (en Windows `%APPDATA%\SIDEA\historial.csv`) y se carga al abrirla. El log lo avisa (`Historial cargado: N incidentes…`), así que la predicción funciona desde el primer minuto. Para empezar de cero, borra ese archivo o usa *Conservar lo aprendido* desmarcado.

---

### Capturas reales

Mapa georreferenciado con los cuatro tipos de incidente pendientes y las ocho unidades en sus bases:

![Incidentes pendientes y ocho unidades en sus bases](docs/capturas/incidentes.png)

Despacho en curso: tres pasos después, las unidades asignadas avanzan por la ruta de Dijkstra hacia los incidentes:

![Unidades en camino hacia los incidentes](docs/capturas/despacho.png)

Después de atender ocho incidentes con la reubicación preventiva activada: una unidad de cada tipo cubre cada una de las dos zonas de mayor riesgo (dibujadas en abanico) y el panel muestra el tiempo de respuesta y el % de uso:

![Reubicación preventiva y estadísticas tras atender incidentes](docs/capturas/comparacion.png)

Zoom 3.8× con la rueda del mouse sobre el centro: cada nodo cae sobre su distrito en el mapa de OpenStreetMap:

![Zoom sobre el centro de Arequipa](docs/capturas/zoom.png)

Clic sobre una unidad en camino: su ruta restante (Dijkstra) se dibuja punteada y la ficha arriba a la derecha resume su estado; el log describe cada despacho:

![Unidad seleccionada con su ruta y su ficha](docs/capturas/seleccion.png)

Tras dos días simulados de demanda por franjas: el panel de predicción con el % de riesgo de cada zona y la pestaña **Respuesta** con la respuesta media por hora:

![Panel de predicción y gráfico de respuesta por hora](docs/capturas/respuesta.png)

Entrada personalizable: clic derecho sobre un distrito (Yura) para crear un incidente eligiendo tipo y prioridad:

![Menú del clic derecho para crear un incidente](docs/capturas/menu_incidente.png)

Diálogo **Configurar escenario…** con flota, demanda, semilla y conservación del historial:

![Diálogo de configuración del escenario](docs/capturas/configurar.png)

Para regenerar las ocho capturas (el segundo argumento, opcional, es una fuente TTF para el modo offscreen):

```bash
QT_QPA_PLATFORM=offscreen ./build/SIDEA_capturas docs/capturas /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

En Windows: `$env:QT_QPA_PLATFORM="offscreen"; .\build\SIDEA_capturas.exe docs\capturas C:/Windows/Fonts/arial.ttf`.

---

### Comparación de estrategias

| Estrategia | Criterio de selección |
|---|---|
| Más cercana | Unidad libre con menor distancia Dijkstra al incidente |
| Prioridad | Según la prioridad del incidente: alta/crítica → la unidad más cercana; baja/media → la menos usada (empate: la más cercana) |
| Balance de carga | Unidad libre con menos incidentes atendidos acumulados |

Resultados del escenario reproducible (24 incidentes, 8 unidades, demanda concentrada en Cerro Colorado):

| Estrategia | Predicción | Atendidos | Respuesta media (ticks) |
|---|---|---:|---:|
| Más cercana | No | 24/24 | 2.250 |
| Más cercana | Sí | 24/24 | 2.000 |
| Prioridad | No | 24/24 | 2.750 |
| Prioridad | Sí | 24/24 | 2.000 |
| Balance de carga | No | 24/24 | 3.083 |
| Balance de carga | Sí | 24/24 | 2.042 |

```bash
./build/SIDEA_comparar > docs/comparacion_prediccion.csv
```

**Escenario por franjas** (`--franjas`): 3 días simulados con el mismo patrón de demanda de la app (80 incidentes por día), reloj simulado y tiempo de respuesta en ticks. Se mide la respuesta media de los días 2 y 3 (el primer día el modelo aprende) y se promedian **20 semillas** distintas, porque con una sola el ruido puede invertir el resultado:

| Estrategia | Sin predicción | Con predicción | Diferencia | Mejora en |
|---|---:|---:|---:|---:|
| Más cercana | 2.958 | 2.683 | −0.275 (−9 %) | 18/20 |
| Prioridad | 3.229 | 3.018 | −0.211 (−7 %) | 16/20 |
| Balance de carga | 3.443 | 3.251 | −0.192 (−6 %) | 13/20 |

```bash
./build/SIDEA_comparar --franjas > docs/comparacion_franjas.csv
```

---

### Predicción de zonas de riesgo

La ciudad simulada tiene un **patrón de demanda por franja horaria** (`PatronDemanda`): el 70 % de los incidentes cae en dos distritos "calientes" de la franja y el resto en cualquier distrito. Los distritos son ilustrativos, no estadísticas oficiales:

| Franja | Horas | Zonas calientes | Tipo típico |
|---|---|---|---|
| Madrugada | 0–5 | Mariano Melgar, Jacobo Hunter | Robo |
| Mañana | 6–11 | Cerro Colorado, Paucarpata | Accidente |
| Tarde | 12–17 | José Luis Bustamante, Miraflores | Urgencia médica |
| Noche | 18–23 | Centro Histórico, Alto Selva Alegre | Robo / incendio |

El 70 % y el ritmo de incidentes se pueden cambiar en **Configurar escenario…**. La central **no conoce** ese patrón: guarda cada incidente con su distrito y hora simulada en `HistorialIncidentes`, y `ModeloPrediccion` calcula el riesgo de cada distrito para la hora actual:

```
riesgo(zona, h) = [0.1 × incidentes en la zona + 0.9 × incidentes en la zona entre h-1 y h+1] / total
```

El primer día simulado el modelo aprende; desde el segundo anticipa la franja: en 200 simulaciones con semillas distintas acierta las dos zonas calientes en el 97 % de las horas centrales de cada franja (test `ElModeloRedescubreLasZonasCalientesDeCadaFranja`). Las 3 zonas de mayor riesgo se dibujan en rojo y la reubicación preventiva usa las 2 primeras.

---

### Mapa georreferenciado

Los 20 nodos usan coordenadas reales (OpenStreetMap Nominatim) proyectadas en Web Mercator por `MapaArequipa::proyectar()`, la misma proyección de la imagen de fondo, por lo que cada nodo cae sobre su distrito en el mapa. Las distancias de las aristas son kilómetros viales definidos en `MapaArequipa.cpp` y no dependen de la posición dibujada. Para regenerar la imagen y su bounding box:

```bash
python tools/generar_mapa_osm.py
```

Mapa base © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).

---

## Patrones de diseño aplicados

| Patrón | Dónde | Por qué |
|---|---|---|
| **Strategy** | `EstrategiaDespacho` + 3 subclases | Cambiar el algoritmo de despacho en tiempo de ejecución sin modificar `CentralDespacho` |
| **Observer** | `IObserver` / `IObservable` → `MainWindow` | La GUI se actualiza automáticamente ante eventos de despacho sin acoplamiento directo |
| **Factory Method** | `UnidadFactory`, `IncidenteFactory` | Crear unidades e incidentes polimórficos sin exponer los constructores concretos |
| **State** | `EstadoLibre`, `EstadoEnRuta`, `EstadoAtendiendo`, `EstadoRegresando` | Cada estado encapsula el comportamiento de la unidad en ese ciclo |
| **Singleton** | `CentralDespacho::instancia()` | Un único punto de acceso al estado global del sistema desde GUI y threads |
| **Adapter** | `MainWindowObserver` | Adapta `IObserver` (C++ puro, llamado desde otros hilos) a un slot Qt encolado (`Qt::QueuedConnection`) en el hilo de la interfaz |
| **Productor-consumidor** | `GeneradorIncidentes` → cola de `CentralDespacho` | El generador produce incidentes y el hilo consumidor de la central los despacha; se coordinan con `mutex` + `condition_variable` |

### Concurrencia

| Hilo | Qué hace | Sincronización |
|---|---|---|
| Interfaz (Qt) | Dibuja el mapa y las estadísticas con un `QTimer` | Recibe los eventos del Observer encolados, nunca toca la lógica directamente |
| Generador (`GeneradorIncidentes`) | Avanza el reloj simulado y crea un incidente cada N ticks | `std::atomic` para el reloj; `condition_variable` para pausar/detener |
| Consumidor de la central | Saca incidentes de la cola por prioridad y asigna unidad con la estrategia activa | `std::mutex` + `condition_variable` sobre la cola |
| Uno por unidad (`SimuladorThread`) | Ejecuta `tick()`: el patrón State mueve la unidad por su ruta | `std::recursive_mutex` en cada `Unidad`; las notificaciones salen fuera del mutex para evitar interbloqueos |

Pausar congela el reloj, el generador y las unidades (la interfaz sigue respondiendo); `Detener` y cerrar la ventana los terminan con `join()` (verificado: cerrar con la simulación corriendo tarda ~50 ms).

---

## Diagramas UML

- [Clases](docs/UML/clases.puml) · [SVG](docs/UML/SIDEA_Clases.svg)
- [Estados de Unidad](docs/UML/estado_unidad.puml) · [SVG](docs/UML/Estado_Unidad.svg)
- [Secuencia de despacho](docs/UML/secuencia_despacho.puml) · [SVG](docs/UML/Secuencia_Despacho.svg)

Para regenerar los SVG con PlantUML:

```bash
java -jar plantuml.jar -charset UTF-8 -tsvg docs/UML/*.puml
```

---

## Compilar

Requiere CMake ≥ 3.20, compilador C++17 y Qt6 (Core, Widgets, Charts). La primera compilación descarga GoogleTest automáticamente vía FetchContent.

**Linux / macOS:**
```bash
sudo apt-get install cmake build-essential qt6-base-dev libqt6charts6-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
./build/SIDEA
```

**Windows (Qt MinGW):** en el instalador de Qt marca *Qt 6.12.1 → MinGW 64-bit*, *Additional Libraries → Qt Charts* (si no aparece, activa el filtro *Deprecated*) y, en *Build Tools*, MinGW 15.1, CMake y Ninja. Qt 6.12.1 está compilado con GCC 15.1, así que usa `mingw1510_64`. Se recomienda Ninja porque tolera rutas con espacios.
```powershell
$env:Path = "C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\Ninja;C:\Qt\Tools\CMake_64\bin;C:\Qt\6.12.1\mingw_64\bin;" + $env:Path
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
cmake --build build
.\build\SIDEA.exe
```

Para abrir `SIDEA.exe` con doble clic o desde otra terminal (sin Qt en el PATH), copia junto al ejecutable las DLL que necesita. Si no, Windows muestra "no se encontró Qt6Charts.dll":
```powershell
C:\Qt\6.12.1\mingw_64\bin\windeployqt.exe --no-translations --no-compiler-runtime build\SIDEA.exe
Copy-Item C:\Qt\Tools\mingw1510_64\bin\libgcc_s_seh-1.dll, C:\Qt\Tools\mingw1510_64\bin\libstdc++-6.dll, C:\Qt\Tools\mingw1510_64\bin\libwinpthread-1.dll build\
# windeployqt solo copia qwindows: SIDEA_capturas (modo offscreen) necesita también este plugin
Copy-Item C:\Qt\6.12.1\mingw_64\plugins\platforms\qoffscreen.dll build\platforms\
```

**Qt Creator:** `File → Open File or Project → CMakeLists.txt`. Qt Creator detecta el proyecto CMake automáticamente y ofrece configurarlo con el kit de Qt6 instalado.

### Correr tests

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

En PowerShell: `$env:QT_QPA_PLATFORM="offscreen"; ctest --test-dir build --output-on-failure`.

102 tests: 92 de lógica (core, estrategias, threading, predicción horaria, reloj, reubicación, pausa, datos de la vista y entrada personalizable: flota y bases automáticas, % en zonas calientes, semilla fija e historial persistente) y 10 de GUI en modo offscreen (incluye seleccionar una unidad con clic, crear un incidente con el menú del clic derecho, configurar el escenario y guardar/cargar el historial). CTest muestra 93 entradas porque los 10 de GUI corren dentro de un solo ejecutable (`SIDEA_gui_tests`). Los tests no leen ni modifican tu `historial.csv` real.

### Ejecutables y herramientas

| Programa | Para qué |
|---|---|
| `SIDEA` | La aplicación |
| `SIDEA_comparar` | Compara estrategias con y sin predicción (CSV en `docs/`) |
| `SIDEA_capturas` | Regenera las capturas de `docs/capturas/` |
| `SIDEA_demo_estados` | Demo de consola del patrón State (ciclo de una unidad) |
| `SIDEA_demo_cola` | Demo de consola del productor-consumidor |
| `tools/verificar_cmake.ps1` | Windows: copia las fuentes a una ruta sin tildes, compila todo, corre los tests, la comparación y las capturas |
| `tools/generar_mapa_osm.py` / `generar_iconos.py` | Regeneran el mapa de fondo y los íconos |

El CI (`.github/workflows/ci.yml`) compila y corre los tests en Ubuntu en cada pull request a `develop` y `main`.

---

## Alcance y limitaciones

- Los distritos calientes por franja son **ilustrativos**, no estadísticas oficiales. Las distancias de las aristas son kilómetros viales aproximados, puestos a mano.
- No hay tráfico: cada tramo dura lo mismo sin importar la hora. Una unidad atiende un incidente a la vez.
- La predicción es **estadística por frecuencias** (zona + franja horaria), no aprendizaje automático. Se valida contra el patrón conocido de la ciudad simulada.
- Con semilla fija se repite la secuencia de incidentes, pero no necesariamente el despacho exacto, porque los hilos no se ejecutan siempre con el mismo timing. Las cifras comparativas salen de `SIDEA_comparar`, que es determinista.

---

## Estructura del proyecto

```
SIDEA/
├── src/
│   ├── core/          # Unidad, Incidente, CentralDespacho, Factories, ConfiguracionEscenario
│   │   └── states/    # Patrón State: Libre, EnRuta, Atendiendo, Regresando
│   ├── graph/         # Grafo<T>, Dijkstra<T>, ColaPrioridad<T>, MapaArequipa
│   ├── strategies/    # Patrón Strategy: 3 estrategias de despacho
│   ├── patterns/      # IObserver / IObservable
│   ├── threading/     # GeneradorIncidentes, SimuladorThread, PatronDemanda
│   ├── gui/           # MainWindow, MapaWidget, PanelControl, EstadisticasWidget, LogPanel, DialogoEscenario
│   ├── stats/         # Estadisticas
│   └── prediction/    # HistorialIncidentes, ModeloPrediccion
├── tests/             # Tests unitarios y de GUI (GoogleTest)
├── examples/          # SIDEA_comparar, SIDEA_capturas y demos de consola
├── tools/             # verificar_cmake.ps1, generar_mapa_osm.py, generar_iconos.py
├── docs/
│   ├── UML/           # Diagramas PlantUML y SVG
│   ├── capturas/      # Capturas reales del ejecutable
│   ├── comparacion_*.csv  # Resultados de SIDEA_comparar
│   └── VALIDACION_S3.md   # Registro de validación
└── assets/            # Mapa OSM de Arequipa e íconos de unidades/incidentes
```
