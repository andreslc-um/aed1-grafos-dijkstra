# Ruta de menor distancia entre dos aeropuertos
Repositorio de la actividad 4 de Algoritmos y Estructuras de Datos I (curso 2026-2027) sobre grafos de Álvaro Parra Sureda y Andrés López Cánovas. Se descargan los datasets de aeropuertos y rutas de OpenFlights y preprocesan en vuelos.graph para calcular la ruta de menor distancia entre dos aeropuertos con Dijkstra, comparando dos implementaciones.

La red de rutas y aeropuertos es un grafo dirigido y ponderado. En este caso los aeropuertos son los vértices, las aristas son las rutas directas entre dos aeropuertos y el peso es la distancia entre los aeropuertos.

Las dos implementaciones de Dijkstra son las siguientes:

| N | Implementación | Orden |
|---|---|---|
| 0 | Búsqueda lineal | O(n²) |
| 1 | Cola de prioridad | O(a·log n) |


## Descargar los datos

```
python3 scripts/descargar_datos.py
```

Esto descarga 'airports.dat' y 'routes.dat' de OpenFlights y crea el fichero 'data/vuelos.graph', con los datos preprocesados que lee el programa en C++.

El script conserva solo los aeropuertos con código IATA y coordenadas válidas y las rutas directas entre ellos. Agrupa en un único arco las aerolíneas que hacen la misma ruta y calcula el peso de cada arco.


## Compilar el programa

```
g++ -O2 -o rutas src/main.cpp
```

Compila el programa principal con una opción de optimización. El programa principal se ejecutará desde el directorio actual haciendo ./rutas.


## Uso del programa

```
./rutas data/vuelos.graph ORIGEN DESTINO [opciones]
```

ORIGEN y DESTINO son los códigos IATA del aeropuerto de origen o destino (MAD, JFK, ...).

| Opción | Descripción | Por defecto |
|---|---|---|
| `-a N`, `--algoritmo N` | Algoritmo: `0` Dijkstra lineal, `1` Dijkstra con cola de prioridad | `0` |
| `-c`, `--comparar` | Ejecuta los dos algoritmos y muestra una tabla de tiempos, nodos expandidos y distancia | desactivado |
| `-r N`, `--repeticiones N` | Repite cada algoritmo N veces y da el tiempo medio | `1` |
| `--mapa` | Genera `ruta.html` con la ruta dibujada con Leaflet y lo abre en el navegador | desactivado |

También se puede usar './rutas --ayuda' para mostrar la ayuda.

### Ejemplos de uso

```
./rutas data/vuelos.graph MAD JFK -a 0                # Dijkstra con búsqueda lineal
./rutas data/vuelos.graph MAD GKA -a 1                # Dijkstra con cola de prioridad
./rutas data/vuelos.graph MAD GKA -a 1 --mapa         # Dijkstra con cola de prioridad y dibuja la ruta en un mapa
./rutas data/vuelos.graph MAD GKA --comparar -r 100   # Compara los dos algoritmos repitiendo 100 veces el experimento
```

La salida muestra el tiempo de ejecución en ms, los nodos expandidos (número de nodos (aeropuertos) visitados antes de alcanzar el destino), la distancia total de la ruta encontrada en km, la ruta utilizada y la distancia directa (si se traza una línea recta entre origen y destino) y la cantidad de veces que la distancia total es mayor que la directa en decimal (si son iguales muestra 1.000 más larga).

Si usamos la opción '-c' muestra una tabla comparativa con el tiempo de ejecución, nodos expandidos, distancia total y algoritmos utilizado.

## Experimentos

Previo al script hay que instalar matplotlib para generar las gráficas.
```
pip install matplotlib
```

```
python3 scripts/analisis.py
```

Ejecuta './rutas --comparar' sobre 15 pares de aeropuertos y genera en 'resultados/':

- 'resultados.csv': distancia, vuelos, nodos expandidos, tiempos de los dos algoritmos y cociente, por par.
- 'entorno.txt': sistema, CPU, versión de g++ y cantidad de repeticiones.
- 'tiempo_vs_expandidos.png', 'expandidos_vs_distancia.png' y 'cociente_por_ruta.png'.

Opciones:

```
python3 scripts/analisis.py -r 200                          # repeticiones por algoritmo y par (por defecto 100)
python3 scripts/analisis.py --pares MAD-CDG MAD-JFK JFK-SYD # otros pares ORIGEN-DESTINO
```

## Estructura
* `src/main.cpp`: programa principal con los algoritmos de Dijkstra con listas de adyacencia.
* `scripts/descargar_datos.py`: descarga y preprocesamiento de los datos de OpenFlights.
* `scripts/analisis.py`: experimentos, CSV y gráficas.
