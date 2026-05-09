import serial
import json
import csv
import sys
import time
from datetime import datetime
from pathlib import Path


class EstacionTerrena:
    def __init__(self, puerto, baudios=9600, carpeta_salida="datos_cansat"):
        self.puerto = puerto
        self.baudios = baudios
        self.xbee = None

        self.carpeta_salida = Path(carpeta_salida)
        self.carpeta_salida.mkdir(parents=True, exist_ok=True)

        fecha_actual = datetime.now().strftime("%Y%m%d_%H%M%S")
        self.nombre_csv = self.carpeta_salida / f"vuelo_cansat_{fecha_actual}.csv"

        self.archivo_csv = None
        self.escritor_csv = None
        self.encabezados_csv = None

        self.buffer = bytearray()
        self.recibiendo_imagen = False
        self.buffer_imagen = bytearray()
        self.contador_imagenes = 0

        self.start_marker = b"IMG_START\n"
        self.end_marker = b"\nIMG_END\n"

    def conectar(self):
        try:
            self.xbee = serial.Serial(self.puerto, self.baudios, timeout=0.1)
            print(f"[SUCCESS] Conectado al XBee en {self.puerto} a {self.baudios} baudios.")
            return True
        except serial.SerialException as e:
            print(f"[ERROR CRITICO] No se pudo abrir {self.puerto}: {e}")
            print("Verifica el puerto, el cable y que Digi XCTU este cerrado.")
            return False

    def inicializar_csv_si_hace_falta(self, datos):
        if self.archivo_csv is None:
            self.archivo_csv = open(self.nombre_csv, mode="w", newline="", encoding="utf-8")
            self.encabezados_csv = ["timestamp_pc"] + list(datos.keys())
            self.escritor_csv = csv.DictWriter(self.archivo_csv, fieldnames=self.encabezados_csv)
            self.escritor_csv.writeheader()
            self.archivo_csv.flush()
            print(f"[INFO] Archivo CSV creado: {self.nombre_csv}")

    def guardar_en_csv(self, datos):
        try:
            self.inicializar_csv_si_hace_falta(datos)

            fila = {"timestamp_pc": datetime.now().strftime("%H:%M:%S.%f")[:-3]}
            for campo in self.encabezados_csv[1:]:
                fila[campo] = datos.get(campo, "")

            self.escritor_csv.writerow(fila)
            self.archivo_csv.flush()
        except Exception as e:
            print(f"[WARN] Error al guardar CSV: {e}")

    def formatear_salida_pantalla(self, datos):
        hora = datetime.now().strftime("%H:%M:%S")

        t_ms = datos.get("t_ms", "N/A")
        temp = datos.get("temp", "N/A")
        pres = datos.get("pres", "N/A")
        alt = datos.get("alt", "N/A")
        ax = datos.get("ax", "N/A")
        ay = datos.get("ay", "N/A")
        az = datos.get("az", "N/A")
        head = datos.get("head", "N/A")

        print(
            f"[{hora}] TELEMETRIA | "
            f"t_ms: {t_ms} | Temp: {temp} °C | Pres: {pres} hPa | Alt: {alt} m | "
            f"Ax: {ax} | Ay: {ay} | Az: {az} | Head: {head}°"
        )

    def procesar_linea_texto(self, linea_bytes):
        linea = linea_bytes.decode("utf-8", errors="ignore").strip()
        if not linea:
            return

        try:
            datos = json.loads(linea)
            if isinstance(datos, dict):
                self.formatear_salida_pantalla(datos)
                self.guardar_en_csv(datos)
            else:
                print(f"[INFO] Trama no JSON-objeto: {linea}")
        except json.JSONDecodeError:
            print(f"[RAW] {linea}")

    def guardar_imagen(self, datos_imagen):
        self.contador_imagenes += 1
        timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        nombre = self.carpeta_salida / f"imagen_cansat_{timestamp}_{self.contador_imagenes:03d}.jpg"

        with open(nombre, "wb") as f:
            f.write(datos_imagen)

        print(f"[IMG] Imagen guardada: {nombre}")
        print(f"[IMG] Tamaño recibido: {len(datos_imagen)} bytes")

    def procesar_buffer(self):
        while True:
            if not self.recibiendo_imagen:
                idx_start = self.buffer.find(self.start_marker)

                if idx_start != -1:
                    texto_antes = self.buffer[:idx_start]
                    self.procesar_texto_acumulado(texto_antes)

                    self.buffer = self.buffer[idx_start + len(self.start_marker):]
                    self.recibiendo_imagen = True
                    self.buffer_imagen.clear()
                    print("[IMG] Inicio de recepcion de imagen detectado.")
                    continue

                ultimo_salto = self.buffer.rfind(b"\n")
                if ultimo_salto != -1:
                    texto_completo = self.buffer[:ultimo_salto + 1]
                    self.procesar_texto_acumulado(texto_completo)
                    self.buffer = self.buffer[ultimo_salto + 1:]

                break

            else:
                idx_end = self.buffer.find(self.end_marker)

                if idx_end != -1:
                    self.buffer_imagen.extend(self.buffer[:idx_end])
                    self.guardar_imagen(self.buffer_imagen)

                    self.buffer = self.buffer[idx_end + len(self.end_marker):]
                    self.buffer_imagen.clear()
                    self.recibiendo_imagen = False
                    print("[IMG] Fin de recepcion de imagen detectado.")
                    continue

                margen = max(0, len(self.buffer) - (len(self.end_marker) - 1))
                if margen > 0:
                    self.buffer_imagen.extend(self.buffer[:margen])
                    self.buffer = self.buffer[margen:]

                break

    def procesar_texto_acumulado(self, bloque):
        lineas = bloque.split(b"\n")
        for linea in lineas:
            if linea.strip():
                self.procesar_linea_texto(linea)

    def iniciar_mision(self):
        if not self.conectar():
            sys.exit(1)

        print("[SISTEMA] Escuchando telemetria e imagenes...")
        print("[SISTEMA] Presiona Ctrl+C para detener.\n")

        try:
            while True:
                n = self.xbee.in_waiting
                if n > 0:
                    datos = self.xbee.read(n)
                    if datos:
                        self.buffer.extend(datos)
                        self.procesar_buffer()
                else:
                    time.sleep(0.01)

        except KeyboardInterrupt:
            print("\n[COMANDO] Mision detenida por el operador.")
        except Exception as e:
            print(f"\n[ERROR INESPERADO] {e}")
        finally:
            self.cerrar_sistema()

    def cerrar_sistema(self):
        print("[SISTEMA] Cerrando recursos...")
        if self.xbee and self.xbee.is_open:
            self.xbee.close()
            print(" -> Puerto serial cerrado.")
        if self.archivo_csv and not self.archivo_csv.closed:
            self.archivo_csv.close()
            print(f" -> CSV guardado: {self.nombre_csv}")
        print("[SISTEMA] Estacion terrena apagada.")


if __name__ == "__main__":
    PUERTO_XBEE = "COM3"
    BAUDIOS = 9600

    ground_station = EstacionTerrena(
        puerto=PUERTO_XBEE,
        baudios=BAUDIOS,
        carpeta_salida="datos_cansat"
    )
    ground_station.iniciar_mision()
