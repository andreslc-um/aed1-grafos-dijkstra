#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using Id = long long;

struct Nodo {
    Id id;
    double latitud;
    double longitud;
    std::string iata;
    std::string nombre;
    std::string ciudad;
    std::string pais;
};

struct Arco {
    int destino;
    double distancia;  // km
    std::string aerolineas;
};

// Resultado de un algoritmo de camino mínimo entre dos aeropuertos.
struct Resultado {
    double distancia = std::numeric_limits<double>::infinity();
    std::vector<int> ruta;      // vacía si no hay ruta
    long long expandidos = -1;  // nodos procesados; -1 si el algoritmo no lo cuenta
};

namespace {

void quitar_retorno(std::string& texto) {
    if (!texto.empty() && texto.back() == '\r') texto.pop_back();
}

std::vector<std::string> dividir_tabuladores(const std::string& linea) {
    std::vector<std::string> campos;
    std::string campo;
    std::stringstream flujo(linea);
    while (std::getline(flujo, campo, '\t')) campos.push_back(campo);
    return campos;
}

std::string a_mayusculas(std::string texto) {
    for (char& c : texto) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return texto;
}

// Escapa un texto para meterlo entre comillas dobles en JavaScript.
std::string escapar_js(const std::string& texto) {
    std::string salida;
    for (char c : texto) {
        if (c == '\\' || c == '"') {
            salida += '\\';
            salida += c;
        } else if (c == '<') {
            salida += "\\u003c";
        } else if (c == '\n' || c == '\r') {
            salida += ' ';
        } else {
            salida += c;
        }
    }
    return salida;
}

int leer_entero(const char* texto, const std::string& opcion) {
    try {
        std::size_t usados = 0;
        const int valor = std::stoi(texto, &usados);
        if (usados != std::string(texto).size()) throw std::invalid_argument("");
        return valor;
    } catch (const std::exception&) {
        throw std::runtime_error("Valor no válido para " + opcion + ": " + texto);
    }
}

}  // namespace

class Grafo {
public:
    static constexpr int NUM_ALGORITMOS = 2;

    static const char* nombre_algoritmo(int algoritmo) {
        static const char* const nombres[NUM_ALGORITMOS] = {
            "Dijkstra O(n^2) (busqueda lineal del minimo)",
            "Dijkstra con cola de prioridad O(a log n)"};
        return nombres[algoritmo];
    }

    explicit Grafo(const std::string& nombre_archivo) {
        std::ifstream archivo(nombre_archivo);
        if (!archivo) {
            throw std::runtime_error("No se puede abrir " + nombre_archivo +
                                     ". Ejecuta primero: make descargar");
        }

        int cantidad_nodos;
        if (!(archivo >> cantidad_nodos) || cantidad_nodos <= 0) {
            throw std::runtime_error("El fichero no contiene un número válido de nodos.");
        }
        nodos_.reserve(cantidad_nodos);
        adyacencia_.resize(cantidad_nodos);

        for (int i = 0; i < cantidad_nodos; ++i) {
            Nodo nodo{};
            if (!(archivo >> nodo.id >> nodo.latitud >> nodo.longitud)) {
                throw std::runtime_error("No se pudo leer un aeropuerto del fichero.");
            }
            std::string resto;
            std::getline(archivo, resto);
            quitar_retorno(resto);
            // resto = "\tIATA\tnombre\tciudad\tpais"; el primer campo queda vacío
            const std::vector<std::string> campos = dividir_tabuladores(resto);
            if (campos.size() < 5) {
                throw std::runtime_error("Aeropuerto con campos incompletos en el fichero.");
            }
            nodo.iata = campos[1];
            nodo.nombre = campos[2];
            nodo.ciudad = campos[3];
            nodo.pais = campos[4];
            indice_[nodo.id] = i;
            indice_iata_[nodo.iata] = i;
            nodos_.push_back(nodo);
        }

        int cantidad_arcos;
        if (!(archivo >> cantidad_arcos) || cantidad_arcos < 0) {
            throw std::runtime_error("El fichero no contiene un número válido de arcos.");
        }
        for (int i = 0; i < cantidad_arcos; ++i) {
            Id origen, destino;
            double distancia;
            if (!(archivo >> origen >> destino >> distancia)) {
                throw std::runtime_error("No se pudo leer un arco del fichero.");
            }
            std::string aerolineas;
            std::getline(archivo, aerolineas);
            quitar_retorno(aerolineas);
            if (!aerolineas.empty() && aerolineas[0] == '\t') aerolineas.erase(0, 1);
            if (indice_.count(origen) && indice_.count(destino) && distancia >= 0.0) {
                adyacencia_[indice_.at(origen)].push_back(
                    {indice_.at(destino), distancia, aerolineas});
            }
        }
    }

    int cantidad_aeropuertos() const { return static_cast<int>(nodos_.size()); }

    int cantidad_rutas() const {
        int total = 0;
        for (const std::vector<Arco>& arcos : adyacencia_) total += static_cast<int>(arcos.size());
        return total;
    }

    // Devuelve el índice del aeropuerto con ese código IATA, o -1 si no existe.
    int buscar_iata(const std::string& iata) const {
        const auto it = indice_iata_.find(a_mayusculas(iata));
        return it == indice_iata_.end() ? -1 : it->second;
    }

    std::string descripcion(int v) const {
        const Nodo& n = nodos_[v];
        return n.iata + " - " + n.nombre + " (" + n.ciudad + ", " + n.pais + ")";
    }

    // Ejecuta el algoritmo indicado (0..NUM_ALGORITMOS-1). No imprime nada.
    Resultado ejecutar(int algoritmo, int origen, int destino) const {
        switch (algoritmo) {
            case 0: return dijkstra_lineal(origen, destino);
            case 1: return dijkstra_cola(origen, destino);
            default: throw std::invalid_argument("Algoritmo desconocido");
        }
    }

    void imprimir_ruta(const Resultado& resultado, int origen, int destino) const {
        if (resultado.ruta.empty()) {
            std::cout << "No hay una ruta entre los aeropuertos seleccionados "
                         "(las rutas son dirigidas).\n";
            return;
        }
        const std::vector<int>& ruta = resultado.ruta;
        std::cout << std::fixed << std::setprecision(1);
        std::cout << "Distancia total: " << resultado.distancia << " km (" << ruta.size() - 1
                  << (ruta.size() - 1 == 1 ? " vuelo" : " vuelos") << ")\n";
        std::cout << "Ruta:\n";
        for (std::size_t i = 1; i < ruta.size(); ++i) {
            const Arco* arco = buscar_arco(ruta[i - 1], ruta[i]);
            if (arco == nullptr) continue;
            std::cout << "  " << nodos_[ruta[i - 1]].iata << " -> " << nodos_[ruta[i]].iata
                      << "  " << arco->distancia << " km  (aerolíneas: " << arco->aerolineas
                      << ")\n";
        }
        const double directa = distancia_geografica(nodos_[origen], nodos_[destino]);
        std::cout << "Distancia directa (círculo máximo): " << directa << " km";
        if (directa > 0.0) {
            std::cout << std::setprecision(3) << "  (la ruta es " << resultado.distancia / directa
                      << " veces más larga)";
        }
        std::cout << '\n';
    }

    // Escribe una página HTML que dibuja la ruta sobre un mapa
    // usando la biblioteca JavaScript Leaflet.
    void escribir_mapa(const std::vector<int>& ruta, const std::string& fichero) const {
        std::ofstream html(fichero);
        if (!html) {
            throw std::runtime_error("No se puede escribir " + fichero);
        }
        html << std::setprecision(8)
             << "<!doctype html>\n<html lang='es'>\n<head>\n<meta charset='utf-8'>\n"
                "<title>Ruta</title>\n"
                "<link rel='stylesheet' href='https://unpkg.com/leaflet@1.9.4/dist/leaflet.css'>\n"
                "<script src='https://unpkg.com/leaflet@1.9.4/dist/leaflet.js'></script>\n"
                "<style>html, body, #mapa { height: 100%; margin: 0; }</style>\n"
                "</head>\n<body>\n<div id='mapa'></div>\n<script>\nconst aeropuertos = [\n";
        // Las longitudes se ajustan para que dos aeropuertos consecutivos nunca
        // estén a más de 180 grados: así los vuelos que cruzan el Pacífico no
        // dan la vuelta al mapa entero.
        double longitud_anterior = 0.0;
        for (std::size_t i = 0; i < ruta.size(); ++i) {
            const Nodo& n = nodos_[ruta[i]];
            double longitud = n.longitud;
            if (i > 0) {
                while (longitud - longitud_anterior > 180.0) longitud -= 360.0;
                while (longitud - longitud_anterior < -180.0) longitud += 360.0;
            }
            longitud_anterior = longitud;
            html << "  [" << n.latitud << ", " << longitud << ", \"" << escapar_js(n.iata)
                 << "\", \"" << escapar_js(n.nombre) << "\"],\n";
        }
        html << "];\n"
                "const mapa = L.map('mapa');\n"
                // Teselas de Esri: funcionan abriendo el fichero directamente
                // (file://), sin servidor ni clave.
                "L.tileLayer('https://server.arcgisonline.com/ArcGIS/rest/services/"
                "World_Street_Map/MapServer/tile/{z}/{y}/{x}', {\n"
                "  maxZoom: 19, attribution: 'Tiles &copy; Esri'\n"
                "}).addTo(mapa);\n"
                "const puntos = aeropuertos.map(a => [a[0], a[1]]);\n"
                "const linea = L.polyline(puntos, { color: 'red', weight: 4 }).addTo(mapa);\n"
                "aeropuertos.forEach(a => {\n"
                "  L.marker([a[0], a[1]]).addTo(mapa).bindPopup(a[2] + ' - ' + a[3]);\n"
                "});\n"
                "mapa.fitBounds(linea.getBounds(), { padding: [30, 30] });\n"
                "</script>\n</body>\n</html>\n";
    }

private:
    static constexpr double infinito() { return std::numeric_limits<double>::infinity(); }

    using Par = std::pair<double, int>;
    using ColaMinima = std::priority_queue<Par, std::vector<Par>, std::greater<Par>>;

    // Arco más corto de u a v (o nullptr si no existe).
    const Arco* buscar_arco(int u, int v) const {
        const Arco* mejor = nullptr;
        for (const Arco& arco : adyacencia_[u]) {
            if (arco.destino == v && (mejor == nullptr || arco.distancia < mejor->distancia)) {
                mejor = &arco;
            }
        }
        return mejor;
    }

    // Reconstruye la ruta siguiendo los predecesores desde el destino.
    static std::vector<int> reconstruir(const std::vector<int>& anterior, int origen, int destino) {
        std::vector<int> ruta;
        for (int actual = destino; actual != -1; actual = anterior[actual]) {
            ruta.push_back(actual);
            if (actual == origen) break;
        }
        if (ruta.empty() || ruta.back() != origen) return {};
        std::reverse(ruta.begin(), ruta.end());
        return ruta;
    }

    // 0. Dijkstra con búsqueda lineal del mínimo: O(V^2 + E).
    Resultado dijkstra_lineal(int origen, int destino) const {
        const int n = static_cast<int>(nodos_.size());
        std::vector<double> distancias(n, infinito());
        std::vector<int> anterior(n, -1);
        std::vector<bool> visitado(n, false);
        Resultado resultado;
        resultado.expandidos = 0;

        distancias[origen] = 0.0;
        for (int i = 0; i < n; ++i) {
            int actual = -1;
            double mejor_distancia = infinito();
            for (int v = 0; v < n; ++v) {
                if (!visitado[v] && distancias[v] < mejor_distancia) {
                    mejor_distancia = distancias[v];
                    actual = v;
                }
            }
            if (actual == -1) break;
            visitado[actual] = true;
            ++resultado.expandidos;
            if (actual == destino) break;

            for (const Arco& arco : adyacencia_[actual]) {
                const double alternativa = distancias[actual] + arco.distancia;
                if (!visitado[arco.destino] && alternativa < distancias[arco.destino]) {
                    distancias[arco.destino] = alternativa;
                    anterior[arco.destino] = actual;
                }
            }
        }

        if (std::isfinite(distancias[destino])) {
            resultado.distancia = distancias[destino];
            resultado.ruta = reconstruir(anterior, origen, destino);
        }
        return resultado;
    }

    // Dijkstra con cola de prioridad (borrado perezoso) desde `origen`: O((n + a) log n).
    // Escribe los costes en dist[0..n) y los predecesores en ant[0..n).
    // Se detiene al escoger el nodo `corte`. Devuelve los nodos expandidos.
    long long dijkstra_desde(int origen, int corte, double* dist, int* ant) const {
        const int n = static_cast<int>(nodos_.size());
        std::fill(dist, dist + n, infinito());
        std::fill(ant, ant + n, -1);
        ColaMinima cola;
        long long expandidos = 0;

        dist[origen] = 0.0;
        cola.push({0.0, origen});
        while (!cola.empty()) {
            const Par tope = cola.top();
            cola.pop();
            const double d = tope.first;
            const int actual = tope.second;
            if (d > dist[actual]) continue;  // entrada obsoleta
            ++expandidos;
            if (actual == corte) break;

            for (const Arco& arco : adyacencia_[actual]) {
                const double alternativa = d + arco.distancia;
                if (alternativa < dist[arco.destino]) {
                    dist[arco.destino] = alternativa;
                    ant[arco.destino] = actual;
                    cola.push({alternativa, arco.destino});
                }
            }
        }
        return expandidos;
    }

    // 1. Dijkstra con cola de prioridad: O(a log n).
    Resultado dijkstra_cola(int origen, int destino) const {
        const int n = static_cast<int>(nodos_.size());
        std::vector<double> distancias(n);
        std::vector<int> anterior(n);
        Resultado resultado;
        resultado.expandidos = dijkstra_desde(origen, destino, distancias.data(), anterior.data());

        if (std::isfinite(distancias[destino])) {
            resultado.distancia = distancias[destino];
            resultado.ruta = reconstruir(anterior, origen, destino);
        }
        return resultado;
    }

    // Distancia ortodrómica (Haversine) en km.
    static double distancia_geografica(const Nodo& a, const Nodo& b) {
        constexpr double radio_tierra = 6371.0088;
        constexpr double pi = 3.14159265358979323846;
        const double a1 = a.latitud * pi / 180.0;
        const double a2 = b.latitud * pi / 180.0;
        const double da = (b.latitud - a.latitud) * pi / 180.0;
        const double dl = (b.longitud - a.longitud) * pi / 180.0;
        const double h = std::sin(da / 2) * std::sin(da / 2) +
                         std::cos(a1) * std::cos(a2) *
                             std::sin(dl / 2) * std::sin(dl / 2);
        return 2 * radio_tierra * std::asin(std::sqrt(h));
    }

    std::vector<Nodo> nodos_;
    std::vector<std::vector<Arco>> adyacencia_;
    std::unordered_map<Id, int> indice_;
    std::unordered_map<std::string, int> indice_iata_;
};

namespace {

void imprimir_ayuda() {
    std::cout << "Uso: ./rutas FICHERO ORIGEN DESTINO [opciones]\n"
                 "ORIGEN y DESTINO son códigos IATA de aeropuerto (MAD, JFK, ...).\n"
                 "Opciones:\n"
                 "  -a, --algoritmo N    algoritmo a usar (por defecto 0):\n";
    for (int i = 0; i < Grafo::NUM_ALGORITMOS; ++i) {
        std::cout << "                         " << i << " = " << Grafo::nombre_algoritmo(i) << '\n';
    }
    std::cout << "  -c, --comparar       ejecuta todos los algoritmos y muestra una tabla de tiempos\n"
                 "  -r, --repeticiones N repite cada algoritmo N veces y da el tiempo medio (por defecto 1)\n"
                 "  --mapa               genera ruta.html y lo abre en el navegador\n"
                 "Ejemplo: ./rutas data/vuelos.graph MAD JFK -a 1\n"
                 "         ./rutas data/vuelos.graph MAD JFK --comparar -r 20\n"
                 "Con --comparar se ejecutan ambos y se comprueba que dan la misma distancia.\n";
}

// Ejecuta el algoritmo `repeticiones` veces y devuelve el tiempo medio en ms.
double medir(const Grafo& grafo, int algoritmo, int origen, int destino, int repeticiones,
             Resultado& resultado) {
    using Reloj = std::chrono::steady_clock;
    const Reloj::time_point inicio = Reloj::now();
    for (int i = 0; i < repeticiones; ++i) resultado = grafo.ejecutar(algoritmo, origen, destino);
    const Reloj::time_point fin = Reloj::now();
    return std::chrono::duration<double, std::milli>(fin - inicio).count() / repeticiones;
}

struct Opciones {
    int algoritmo = 0;
    bool comparar = false;
    bool mostrar_mapa = false;
    int repeticiones = 1;
};

Opciones leer_opciones(int argc, char* argv[]) {
    Opciones opciones;
    for (int i = 4; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool lleva_valor = arg == "-a" || arg == "--algoritmo" || arg == "-r" ||
                                 arg == "--repeticiones";
        if (lleva_valor && i + 1 >= argc) {
            throw std::runtime_error("Falta el valor de " + arg);
        }
        if (arg == "-a" || arg == "--algoritmo") {
            opciones.algoritmo = leer_entero(argv[++i], arg);
            if (opciones.algoritmo < 0 || opciones.algoritmo >= Grafo::NUM_ALGORITMOS) {
                throw std::runtime_error("El algoritmo debe estar entre 0 y " +
                                         std::to_string(Grafo::NUM_ALGORITMOS - 1));
            }
        } else if (arg == "-r" || arg == "--repeticiones") {
            opciones.repeticiones = leer_entero(argv[++i], arg);
            if (opciones.repeticiones < 1) {
                throw std::runtime_error("Las repeticiones deben ser al menos 1");
            }
        } else if (arg == "-c" || arg == "--comparar") {
            opciones.comparar = true;
        } else if (arg == "--mapa") {
            opciones.mostrar_mapa = true;
        } else {
            throw std::runtime_error("Opción desconocida: " + arg + " (usa --ayuda)");
        }
    }
    return opciones;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--ayuda") {
        imprimir_ayuda();
        return 0;
    }
    if (argc < 4) {
        std::cerr << "Uso: ./rutas FICHERO ORIGEN DESTINO [opciones]\n"
                     "Consulta ./rutas --ayuda para ver las opciones.\n";
        return 1;
    }

    try {
        const Opciones opciones = leer_opciones(argc, argv);
        const Grafo grafo(argv[1]);
        const int origen = grafo.buscar_iata(argv[2]);
        const int destino = grafo.buscar_iata(argv[3]);
        if (origen == -1 || destino == -1) {
            throw std::runtime_error(std::string("Código IATA desconocido o sin rutas: ") +
                                     (origen == -1 ? argv[2] : argv[3]));
        }

        std::cout << "Grafo: " << grafo.cantidad_aeropuertos() << " aeropuertos, "
                  << grafo.cantidad_rutas() << " rutas dirigidas\n";
        std::cout << "Origen: " << grafo.descripcion(origen) << '\n';
        std::cout << "Destino: " << grafo.descripcion(destino) << '\n';
        if (origen == destino) {
            std::cout << "El origen y el destino son el mismo aeropuerto.\n";
            return 0;
        }

        Resultado mostrado;  // el que se imprime y se dibuja en el mapa
        if (opciones.comparar) {
            std::vector<Resultado> resultados(Grafo::NUM_ALGORITMOS);
            std::vector<double> tiempos(Grafo::NUM_ALGORITMOS);
            for (int a = 0; a < Grafo::NUM_ALGORITMOS; ++a) {
                std::cerr << "Ejecutando " << Grafo::nombre_algoritmo(a) << "...\n";
                tiempos[a] = medir(grafo, a, origen, destino, opciones.repeticiones, resultados[a]);
            }

            std::cout << "\nComparativa (" << opciones.repeticiones
                      << (opciones.repeticiones == 1 ? " ejecución" : " ejecuciones")
                      << " por algoritmo, tiempo medio):\n";
            std::cout << std::right << std::setw(3) << "#" << std::setw(14) << "Tiempo (ms)"
                      << std::setw(12) << "Expandidos" << std::setw(16) << "Distancia (km)"
                      << "  Algoritmo\n";
            for (int a = 0; a < Grafo::NUM_ALGORITMOS; ++a) {
                std::cout << std::fixed << std::setw(3) << a << std::setw(14)
                          << std::setprecision(3) << tiempos[a] << std::setw(12);
                if (resultados[a].expandidos < 0) {
                    std::cout << "-";
                } else {
                    std::cout << resultados[a].expandidos;
                }
                std::cout << std::setw(16) << std::setprecision(3) << resultados[a].distancia
                          << "  " << Grafo::nombre_algoritmo(a) << '\n';
            }

            bool coinciden = true;
            for (int a = 1; a < Grafo::NUM_ALGORITMOS; ++a) {
                const double d0 = resultados[0].distancia;
                const double da = resultados[a].distancia;
                const bool ambos_inf = !std::isfinite(d0) && !std::isfinite(da);
                if (!ambos_inf && std::fabs(d0 - da) > 1e-6 * std::max(1.0, std::fabs(d0))) {
                    coinciden = false;
                }
            }
            std::cout << (coinciden ? "Todos los algoritmos coinciden en la distancia mínima.\n"
                                    : "ATENCIÓN: los algoritmos NO coinciden en la distancia.\n")
                      << '\n';
            mostrado = resultados[0];
        } else {
            std::cout << "Algoritmo: " << opciones.algoritmo << " - "
                      << Grafo::nombre_algoritmo(opciones.algoritmo) << '\n';
            const double tiempo = medir(grafo, opciones.algoritmo, origen, destino,
                                        opciones.repeticiones, mostrado);
            std::cout << std::fixed << std::setprecision(3) << "Tiempo: " << tiempo << " ms";
            if (opciones.repeticiones > 1) {
                std::cout << " (media de " << opciones.repeticiones << " ejecuciones)";
            }
            std::cout << '\n';
            if (mostrado.expandidos >= 0) {
                std::cout << "Nodos expandidos: " << mostrado.expandidos << '\n';
            }
        }
        grafo.imprimir_ruta(mostrado, origen, destino);

        if (opciones.mostrar_mapa && !mostrado.ruta.empty()) {
            const std::string fichero_mapa = "ruta.html";
            grafo.escribir_mapa(mostrado.ruta, fichero_mapa);
            std::cout << "Mapa guardado en " << fichero_mapa << '\n';
#if defined(_WIN32)
            const std::string orden = "start \"\" \"" + fichero_mapa + "\"";
#elif defined(__APPLE__)
            const std::string orden = "open " + fichero_mapa + " >/dev/null 2>&1 &";
#else
            // En WSL se usa el navegador de Windows; en Linux, el predeterminado.
            const std::string abrir =
                std::getenv("WSL_DISTRO_NAME") ? "explorer.exe " : "xdg-open ";
            const std::string orden = abrir + fichero_mapa + " >/dev/null 2>&1 &";
#endif
            if (std::system(orden.c_str()) != 0) {
                std::cout << "Ábrelo manualmente en el navegador.\n";
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
