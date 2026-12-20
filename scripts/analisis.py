#!/usr/bin/env python3
"""Ejecuta ./rutas --comparar sobre varios pares de aeropuertos, guarda los
resultados en un CSV y genera las gráficas del análisis.

Uso (desde la raíz del proyecto, con ./rutas compilado y data/vuelos.graph):
    python3 scripts/analisis.py
    python3 scripts/analisis.py -r 1000 --pares MAD-CDG MAD-JFK JFK-SYD

Genera en resultados/:
    resultados.csv, entorno.txt,
    tiempo_vs_expandidos.png, expandidos_vs_distancia.png, cociente_por_ruta.png
"""

import argparse
import csv
import platform
import re
import subprocess
from pathlib import Path

import matplotlib

matplotlib.use("Agg")  # sin ventana: funciona también por SSH
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parent.parent

PARES_POR_DEFECTO = [
    "MAD-CDG", "MAD-LHR", "MAD-JFK", "MAD-LAX", "MAD-NRT", "MAD-SYD", "MAD-GKA",
    "JFK-LHR", "JFK-SYD", "LHR-SIN", "FRA-JNB", "DXB-LAX", "ATL-PEK", "GRU-MAD", "MAD-SCL",
]

# Fila de la tabla de ./rutas --comparar:  "  0   0.253   62   1064.514  Dijkstra ..."
FILA = re.compile(r"^\s*([01])\s+([\d.]+)\s+(\d+)\s+([\d.]+)\s+\S")
VUELOS = re.compile(r"Distancia total: ([\d.]+) km \((\d+) vuelos?\)")
RATIO = re.compile(r"la ruta es ([\d.]+) veces")


def ejecutar_par(rutas, grafo, origen, destino, repeticiones):
    """Devuelve un dict con las medidas del par, o None si no hay ruta."""
    salida = subprocess.run(
        [str(rutas), str(grafo), origen, destino, "--comparar", "-r", str(repeticiones)],
        capture_output=True, text=True,
    )
    if salida.returncode != 0:
        print(f"  {origen}-{destino}: error: {salida.stderr.strip()}")
        return None
    filas = {}
    for linea in salida.stdout.splitlines():
        m = FILA.match(linea)
        if m:
            filas[int(m.group(1))] = (float(m.group(2)), int(m.group(3)), float(m.group(4)))
    resumen = VUELOS.search(salida.stdout)
    if 0 not in filas or 1 not in filas or resumen is None:
        print(f"  {origen}-{destino}: sin ruta o salida no reconocida, se omite")
        return None
    if "NO coinciden" in salida.stdout:
        print(f"  {origen}-{destino}: ATENCIÓN, los algoritmos no coinciden en la distancia")
    ratio = RATIO.search(salida.stdout)
    return {
        "origen": origen,
        "destino": destino,
        "distancia_km": float(resumen.group(1)),
        "vuelos": int(resumen.group(2)),
        "expandidos": filas[0][1],
        "t0_ms": filas[0][0],
        "t1_ms": filas[1][0],
        "cociente_tiempos": filas[0][0] / filas[1][0],
        "ruta_vs_directa": float(ratio.group(1)) if ratio else 1.0,
    }


def pendiente_origen(x, y):
    """Pendiente de la recta y = m x (mínimos cuadrados forzando el origen)."""
    return float(np.sum(x * y) / np.sum(x * x))


def grafica_tiempo_expandidos(datos, destino):
    x = np.array([d["expandidos"] for d in datos], dtype=float)
    t0 = np.array([d["t0_ms"] for d in datos])
    t1 = np.array([d["t1_ms"] for d in datos])
    m0, m1 = pendiente_origen(x, t0), pendiente_origen(x, t1)
    xs = np.linspace(0, x.max() * 1.05, 100)
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.scatter(x, t0, label=f"Dijkstra O(n²)  ({m0 * 1000:.2f} µs/nodo)", color="tab:red")
    ax.scatter(x, t1, label=f"Dijkstra con cola  ({m1 * 1000:.2f} µs/nodo)", color="tab:blue")
    ax.plot(xs, m0 * xs, "--", color="tab:red", alpha=0.6)
    ax.plot(xs, m1 * xs, "--", color="tab:blue", alpha=0.6)
    ax.set_xlabel("Nodos expandidos")
    ax.set_ylabel("Tiempo medio (ms)")
    ax.set_title("Tiempo frente a nodos expandidos")
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(destino, dpi=150)
    plt.close(fig)
    return m0, m1


def grafica_expandidos_distancia(datos, n_aeropuertos, destino):
    dist = np.array([d["distancia_km"] for d in datos])
    exp = np.array([d["expandidos"] for d in datos])
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.scatter(dist, exp, color="tab:green")
    if n_aeropuertos:
        ax.axhline(n_aeropuertos, color="gray", linestyle=":", label=f"n = {n_aeropuertos}")
        ax.legend()
    ax.set_xlabel("Distancia de la ruta mínima (km)")
    ax.set_ylabel("Nodos expandidos")
    ax.set_title("Nodos expandidos frente a distancia")
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(destino, dpi=150)
    plt.close(fig)


def grafica_cociente(datos, destino):
    datos = sorted(datos, key=lambda d: d["expandidos"])
    etiquetas = [f"{d['origen']}-{d['destino']}" for d in datos]
    valores = [d["cociente_tiempos"] for d in datos]
    fig, ax = plt.subplots(figsize=(8, 4.5))
    ax.bar(etiquetas, valores, color="tab:purple")
    ax.set_ylabel("Tiempo alg. 0 / tiempo alg. 1")
    ax.set_title("Cuántas veces es más rápido Dijkstra con cola (orden: nodos expandidos)")
    ax.tick_params(axis="x", rotation=60)
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(destino, dpi=150)
    plt.close(fig)


def info_entorno(rutas, repeticiones):
    """Datos del equipo y del compilador, para citarlos en la memoria."""
    cpu = platform.processor() or "desconocida"
    try:
        for linea in Path("/proc/cpuinfo").read_text().splitlines():
            if linea.startswith("model name"):
                cpu = linea.split(":", 1)[1].strip()
                break
    except OSError:
        pass
    try:
        gpp = subprocess.run(["g++", "--version"], capture_output=True, text=True).stdout
        gpp = gpp.splitlines()[0]
    except (OSError, IndexError):
        gpp = "desconocido"
    return (
        f"Sistema: {platform.platform()}\n"
        f"CPU: {cpu}\n"
        f"Compilador: {gpp}\n"
        f"Ejecutable: {rutas}\n"
        f"Repeticiones por algoritmo y par: {repeticiones}\n"
        "Recuerda compilar con: g++ -O2 -o rutas src/main.cpp\n"
    )


def contar_aeropuertos(grafo):
    try:
        with open(grafo, encoding="utf-8") as f:
            return int(f.readline())
    except (OSError, ValueError):
        return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--rutas", default=str(ROOT / "rutas"), help="ejecutable compilado")
    parser.add_argument("--grafo", default=str(ROOT / "data" / "vuelos.graph"))
    parser.add_argument("-r", "--repeticiones", type=int, default=500,
                        help="repeticiones por algoritmo y par (por defecto 500)")
    parser.add_argument("--pares", nargs="+", default=PARES_POR_DEFECTO,
                        help="pares ORIGEN-DESTINO, por ejemplo MAD-JFK")
    parser.add_argument("--salida", default=str(ROOT / "resultados"), help="carpeta de salida")
    args = parser.parse_args()

    rutas, grafo, salida = Path(args.rutas), Path(args.grafo), Path(args.salida)
    if not rutas.exists():
        raise SystemExit(f"No existe {rutas}. Compila primero con: make")
    if not grafo.exists():
        raise SystemExit(f"No existe {grafo}. Genéralo primero con: make descargar")
    salida.mkdir(parents=True, exist_ok=True)

    datos = []
    for par in args.pares:
        origen, _, destino = par.partition("-")
        if not origen or not destino:
            raise SystemExit(f"Par no válido: {par} (usa ORIGEN-DESTINO)")
        print(f"Midiendo {origen} -> {destino} ...")
        resultado = ejecutar_par(rutas, grafo, origen.upper(), destino.upper(), args.repeticiones)
        if resultado:
            datos.append(resultado)
    if len(datos) < 2:
        raise SystemExit("Hacen falta al menos 2 pares con ruta para generar las gráficas.")

    campos = list(datos[0].keys())
    with (salida / "resultados.csv").open("w", newline="", encoding="utf-8") as f:
        escritor = csv.DictWriter(f, fieldnames=campos, lineterminator="\n")
        escritor.writeheader()
        escritor.writerows(datos)

    (salida / "entorno.txt").write_text(info_entorno(rutas, args.repeticiones), encoding="utf-8")

    m0, m1 = grafica_tiempo_expandidos(datos, salida / "tiempo_vs_expandidos.png")
    grafica_expandidos_distancia(datos, contar_aeropuertos(grafo),
                                 salida / "expandidos_vs_distancia.png")
    grafica_cociente(datos, salida / "cociente_por_ruta.png")

    cocientes = [d["cociente_tiempos"] for d in datos]
    print(f"\n{len(datos)} pares medidos. Resultados en {salida}/")
    print(f"Coste por nodo expandido: alg. 0 = {m0 * 1000:.3f} µs, alg. 1 = {m1 * 1000:.3f} µs")
    print(f"Cociente de tiempos (alg. 0 / alg. 1): mín {min(cocientes):.1f}, "
          f"máx {max(cocientes):.1f}, media {np.mean(cocientes):.1f}")


if __name__ == "__main__":
    main()
