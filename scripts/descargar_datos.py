#!/usr/bin/env python3
"""Descarga la red de rutas aéreas de OpenFlights y la convierte a formato de texto."""

import argparse
import csv
import math
import urllib.request
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
URL_BASE = "https://raw.githubusercontent.com/jpatokal/openflights/master/data/"
RADIO_TIERRA_KM = 6371.0088


def descargar_si_falta(carpeta, nombre):
    destino = carpeta / nombre
    if destino.exists():
        print(f"Usando {destino} (ya existe)")
        return
    carpeta.mkdir(parents=True, exist_ok=True)
    print(f"Descargando {nombre}...")
    try:
        urllib.request.urlretrieve(URL_BASE + nombre, destino)
    except OSError as error:
        if destino.exists():
            destino.unlink()
        raise SystemExit(
            f"No se pudo descargar {nombre}: {error}\n"
            f"Descárgalo a mano de https://openflights.org/data.php y colócalo en {carpeta}"
        )


def haversine(lat1, lon1, lat2, lon2):
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dphi = p2 - p1
    dlam = math.radians(lon2 - lon1)
    a = math.sin(dphi / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dlam / 2) ** 2
    return 2 * RADIO_TIERRA_KM * math.asin(math.sqrt(a))


def limpiar(texto):
    texto = str(texto).replace("\t", " ").replace("\n", " ").replace("\r", " ").strip()
    return texto if texto else "-"


def leer_aeropuertos(fichero):
    """Devuelve {id_openflights: datos}. Solo aeropuertos con IATA y coordenadas válidas."""
    aeropuertos = {}
    iatas = set()
    descartados = 0
    with fichero.open(encoding="utf-8", newline="") as file:
        for fila in csv.reader(file):
            if len(fila) < 8:
                descartados += 1
                continue
            try:
                id_aeropuerto = int(fila[0])
                latitud = float(fila[6])
                longitud = float(fila[7])
            except ValueError:
                descartados += 1
                continue
            iata = fila[4].strip().upper()
            coordenadas_validas = -90 <= latitud <= 90 and -180 <= longitud <= 180
            if len(iata) != 3 or not iata.isalpha() or iata in iatas or not coordenadas_validas:
                descartados += 1
                continue
            iatas.add(iata)
            aeropuertos[id_aeropuerto] = {
                "iata": iata,
                "nombre": limpiar(fila[1]),
                "ciudad": limpiar(fila[2]),
                "pais": limpiar(fila[3]),
                "lat": latitud,
                "lon": longitud,
            }
    return aeropuertos, descartados


def leer_rutas(fichero, aeropuertos):
    """Devuelve {(origen, destino): {aerolíneas}}: una arista por par dirigido."""
    arcos = {}
    ignoradas = 0
    with fichero.open(encoding="utf-8", newline="") as file:
        for fila in csv.reader(file):
            if len(fila) < 8:
                ignoradas += 1
                continue
            aerolinea, origen, destino, escalas = fila[0], fila[3], fila[5], fila[7]
            try:
                origen = int(origen)
                destino = int(destino)
            except ValueError:  # los campos desconocidos son \N
                ignoradas += 1
                continue
            if escalas.strip() != "0":  # solo vuelos directos
                ignoradas += 1
                continue
            if origen == destino or origen not in aeropuertos or destino not in aeropuertos:
                ignoradas += 1
                continue
            arcos.setdefault((origen, destino), set()).add(limpiar(aerolinea))
    return arcos, ignoradas


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--carpeta", default=str(ROOT / "data"),
                        help="carpeta con airports.dat y routes.dat (se descargan si faltan)")
    parser.add_argument("--salida", default=None,
                        help="fichero .graph de salida (por defecto <carpeta>/vuelos.graph)")
    args = parser.parse_args()
    carpeta = Path(args.carpeta)
    salida = Path(args.salida) if args.salida else carpeta / "vuelos.graph"

    descargar_si_falta(carpeta, "airports.dat")
    descargar_si_falta(carpeta, "routes.dat")

    print("Leyendo aeropuertos y rutas...")
    aeropuertos, descartados = leer_aeropuertos(carpeta / "airports.dat")
    arcos, ignoradas = leer_rutas(carpeta / "routes.dat", aeropuertos)

    # Solo se conservan los aeropuertos que aparecen en alguna ruta.
    usados = sorted({o for o, _ in arcos} | {d for _, d in arcos})

    salida.parent.mkdir(parents=True, exist_ok=True)
    with salida.open("w", encoding="utf-8", newline="\n") as file:
        file.write(f"{len(usados)}\n")
        for id_aeropuerto in usados:
            a = aeropuertos[id_aeropuerto]
            file.write(
                f"{id_aeropuerto} {a['lat']:.6f} {a['lon']:.6f}"
                f"\t{a['iata']}\t{a['nombre']}\t{a['ciudad']}\t{a['pais']}\n"
            )
        file.write(f"{len(arcos)}\n")
        for (origen, destino), aerolineas in sorted(arcos.items()):
            o, d = aeropuertos[origen], aeropuertos[destino]
            distancia = haversine(o["lat"], o["lon"], d["lat"], d["lon"])
            file.write(f"{origen} {destino} {distancia:.3f}\t{','.join(sorted(aerolineas))}\n")

    print(f"Aeropuertos descartados (sin IATA/coordenadas o repetidos): {descartados}")
    print(f"Filas de rutas ignoradas (sin datos, con escalas, bucles...): {ignoradas}")
    print(f"Guardados {len(usados)} aeropuertos y {len(arcos)} rutas en {salida}")


if __name__ == "__main__":
    main()
