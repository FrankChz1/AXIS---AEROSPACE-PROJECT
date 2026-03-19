import serial
import json
import threading
import time
import csv
import os
from flask import Flask, jsonify, render_template_string

app = Flask(__name__)

# ==========================================
# CONFIGURACIÓN DE LA MISIÓN
# ==========================================
PUERTO = 'COM10'
BAUDIOS = 115200
ARCHIVO_CSV = 'registro_vuelo.csv'

# Estructura de datos global
datos_sensor = {
    "temp": 0.0, "pres": 0.0, "alt": 0.0, 
    "ax": 0.0, "ay": 0.0, "az": 0.0,
    "gx": 0.0, "gy": 0.0, "gz": 0.0
}

# ==========================================
# FUNCIONES DE TELEMETRÍA (BACKEND)
# ==========================================
def inicializar_csv():
    """Crea el archivo CSV con los encabezados si no existe."""
    if not os.path.exists(ARCHIVO_CSV):
        with open(ARCHIVO_CSV, mode='w', newline='') as file:
            writer = csv.writer(file)
            writer.writerow(["Timestamp", "Temp(C)", "Pres(hPa)", "Alt(m)", "Ax(m/s2)", "Ay(m/s2)", "Az(m/s2)", "Gx(deg/s)", "Gy(deg/s)", "Gz(deg/s)"])

def guardar_en_csv(datos):
    """Guarda una fila de datos en el archivo CSV."""
    with open(ARCHIVO_CSV, mode='a', newline='') as file:
        writer = csv.writer(file)
        tiempo_actual = time.strftime("%H:%M:%S")
        writer.writerow([
            tiempo_actual, datos['temp'], datos['pres'], datos['alt'],
            datos['ax'], datos['ay'], datos['az'],
            datos['gx'], datos['gy'], datos['gz']
        ])

def leer_arduino():
    """Hilo secundario que lee constantemente el puerto serial."""
    global datos_sensor
    inicializar_csv()
    
    try:
        arduino = serial.Serial(PUERTO, BAUDIOS, timeout=1)
        time.sleep(2) 
        print(f"\n✅ ESTACIÓN TERRENA ACTIVA.")
        print(f"📡 Recibiendo telemetría en {PUERTO}...")
        print(f"💾 Guardando respaldo en {ARCHIVO_CSV}...\n")
        
        while True:
            if arduino.in_waiting > 0:
                linea = arduino.readline().decode('utf-8', errors='ignore').strip()
                if linea:
                    try:
                        # Convertimos a diccionario y actualizamos la variable global
                        datos_nuevos = json.loads(linea)
                        datos_sensor = datos_nuevos
                        
                        # Guardamos en la caja negra (CSV)
                        guardar_en_csv(datos_nuevos)
                    except json.JSONDecodeError:
                        pass # Ignoramos tramas de datos corruptas
            time.sleep(0.05) 
            
    except serial.SerialException as e:
        print(f"\n❌ Error Crítico de Conexión: {e}")
        print("Asegúrate de que el Arduino esté conectado y el Monitor Serial cerrado.")

# Lanzar la lectura serial en segundo plano
threading.Thread(target=leer_arduino, daemon=True).start()

# ==========================================
# INTERFAZ DE ESTACIÓN TERRENA (FRONTEND)
# ==========================================
HTML_TEMPLATE = """
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>AXIS TEAM - UTEC Ground Station</title>
    <script src="https://cdn.tailwindcss.com"></script>
    <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
    <style>
        @import url('https://fonts.googleapis.com/css2?family=Rajdhani:wght@500;700&family=Roboto+Mono:wght@400;700&display=swap');
        body { font-family: 'Rajdhani', sans-serif; }
        .data-font { font-family: 'Roboto Mono', monospace; }
        
        /* Custom Colors for Misión Espacial & UTEC */
        .bg-utec-blue { background-color: #002B7A; }
        .text-utec-blue { color: #002B7A; }
        .bg-utec-gold { background-color: #D59F0F; }
        .text-utec-gold { color: #D59F0F; }
        .border-utec-gold { border-color: #D59F0F; }
        .text-utec-cyan { color: #00ffff; }
        .text-utec-white { color: #ffffff; }
        
        /* Ocultar pestañas no activas */
        .tab-content { display: none; }
        .tab-content.active { display: block; }
        
        /* Evitar subrayados de altitud y presion en móviles (telephone format detection) */
        span[id$="alt"], span[id$="pres"] { text-decoration: none !important; color: inherit !important; }
        
        /* Estilos generales modernos */
        body { -webkit-user-select: none; user-select: none; }
        .no-select { user-select: none; }
    </style>
</head>
<body class="bg-[#0b1120] text-slate-300 min-h-screen flex flex-col md:flex-row">

    <nav class="w-full md:w-72 bg-[#0f172a] border-b md:border-b-0 md:border-r border-slate-700 p-4 md:p-5 flex flex-col shadow-2xl z-10">
        
        <div class="mb-6 text-center md:text-left no-select">
            <h1 class="text-3xl md:text-4xl font-extrabold text-white uppercase tracking-wider">AXIS<span class="text-utec-gold">TEAM</span></h1>
            <div class="flex flex-col items-center md:items-start text-sm md:text-base font-bold tracking-wider mt-1">
                <span class="text-utec-white text-[10px] md:text-xs">UNIVERSIDAD DE INGENIERÍA Y TECNOLOGÍA</span>
                <span class="text-utec-cyan text-xs md:text-sm">UTEC</span>
            </div>
            
            <div class="mt-3 flex items-center justify-center md:justify-start text-xs text-emerald-400 bg-emerald-900/20 py-2 px-3 rounded-lg border border-emerald-800/50">
                <span class="w-2.5 h-2.5 bg-emerald-500 rounded-full animate-pulse mr-2 shadow-[0_0_8px_#10b981]"></span>
                LINK ESTABLECIDO
            </div>
        </div>

        <div class="flex flex-row md:flex-col gap-2 overflow-x-auto pb-2 md:pb-0 scroll-smooth">
            <button onclick="switchTab('dashboard')" id="btn-dashboard" class="nav-btn w-full text-left px-4 py-3 rounded-xl bg-utec-blue text-white font-bold transition-all whitespace-nowrap">
                ⊞ Panel Principal
            </button>
            <button onclick="switchTab('graficas')" id="btn-graficas" class="nav-btn w-full text-left px-4 py-3 rounded-xl hover:bg-slate-800 text-slate-400 transition-all whitespace-nowrap">
                📈 Gráficas de Vuelo
            </button>
            <button onclick="switchTab('gps')" id="btn-gps" class="nav-btn w-full text-left px-4 py-3 rounded-lg hover:bg-slate-800 transition-all text-slate-500 whitespace-nowrap">
                🌍 Mapa / GPS
            </button>
            <button onclick="switchTab('config')" id="btn-config" class="nav-btn w-full text-left px-4 py-3 rounded-lg hover:bg-slate-800 transition-all text-slate-500 whitespace-nowrap">
                ⚙️ Configuración
            </button>
        </div>
    </nav>

    <main class="flex-1 p-4 md:p-8 overflow-y-auto">
        
        <div id="dashboard" class="tab-content active">
            <h3 class="text-2xl font-bold text-white mb-6 border-b border-slate-700 pb-2">Telemetría de Carga Útil (GY-91)</h3>
            
            <div class="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-4 md:gap-6">
                <div class="bg-slate-800/50 p-6 rounded-xl border-t-4 border-utec-gold shadow-lg flex flex-col justify-between backdrop-blur-sm">
                    <span class="text-slate-400 uppercase tracking-widest text-xs md:text-sm font-bold">Altitud Estimada</span>
                    <div class="text-right mt-4">
                        <span id="alt" class="text-5xl md:text-6xl font-bold text-white data-font">0.00</span>
                        <span class="text-utec-gold font-bold ml-1 text-xl">m</span>
                    </div>
                </div>

                <div class="bg-slate-800/50 p-6 rounded-xl border border-slate-700 shadow-lg flex flex-col justify-between backdrop-blur-sm">
                    <span class="text-slate-400 uppercase tracking-widest text-xs md:text-sm font-bold">Presión Atmosférica</span>
                    <div class="text-right mt-4">
                        <span id="pres" class="text-4xl md:text-5xl font-bold text-sky-400 data-font">0.00</span>
                        <span class="text-slate-500 ml-1">hPa</span>
                    </div>
                </div>

                <div class="bg-slate-800/50 p-6 rounded-xl border border-slate-700 shadow-lg flex flex-col justify-between backdrop-blur-sm col-span-1 md:col-span-2 lg:col-span-1">
                    <span class="text-slate-400 uppercase tracking-widest text-xs md:text-sm font-bold">Temperatura Int.</span>
                    <div class="text-right mt-4">
                        <span id="temp" class="text-4xl md:text-5xl font-bold text-orange-400 data-font">0.00</span>
                        <span class="text-slate-500 ml-1">°C</span>
                    </div>
                </div>

                <div class="bg-slate-800/50 p-6 rounded-xl border border-slate-700 shadow-lg col-span-1 md:col-span-2 lg:col-span-1 backdrop-blur-sm">
                    <span class="text-slate-400 uppercase tracking-widest text-xs md:text-sm font-bold block mb-4">Aceleración (m/s²)</span>
                    <div class="space-y-3 data-font text-base md:text-lg">
                        <div class="flex justify-between items-center bg-[#0b1120] px-4 py-2.5 rounded-lg border border-slate-700/50">
                            <span class="text-red-400 font-bold">X</span> <span id="ax" class="text-white">0.00</span>
                        </div>
                        <div class="flex justify-between items-center bg-[#0b1120] px-4 py-2.5 rounded-lg border border-slate-700/50">
                            <span class="text-green-400 font-bold">Y</span> <span id="ay" class="text-white">0.00</span>
                        </div>
                        <div class="flex justify-between items-center bg-[#0b1120] px-4 py-2.5 rounded-lg border-l-2 border-utec-gold border-y border-r border-slate-700/50">
                            <span class="text-blue-400 font-bold">Z (Gravedad)</span> <span id="az" class="text-white font-bold">0.00</span>
                        </div>
                    </div>
                </div>

                <div class="bg-slate-800/50 p-6 rounded-xl border border-slate-700 shadow-lg col-span-1 md:col-span-2 lg:col-span-2 backdrop-blur-sm">
                    <span class="text-slate-400 uppercase tracking-widest text-xs md:text-sm font-bold block mb-4">Velocidad Angular (°/s)</span>
                    <div class="grid grid-cols-1 md:grid-cols-3 gap-3 md:gap-4 data-font text-center">
                        <div class="bg-[#0b1120] p-4 rounded-xl border-b-2 border-red-500/50">
                            <span class="block text-slate-500 text-xs md:text-sm font-sans uppercase tracking-widest">Rot X (Pitch)</span>
                            <span id="gx" class="text-2xl md:text-3xl text-white mt-1 sm:mt-2">0.00</span>
                        </div>
                        <div class="bg-[#0b1120] p-4 rounded-xl border-b-2 border-green-500/50">
                            <span class="block text-slate-500 text-xs md:text-sm font-sans uppercase tracking-widest">Rot Y (Roll)</span>
                            <span id="gy" class="text-2xl md:text-3xl text-white mt-1 sm:mt-2">0.00</span>
                        </div>
                        <div class="bg-[#0b1120] p-4 rounded-xl border-b-2 border-blue-500/50">
                            <span class="block text-slate-500 text-xs md:text-sm font-sans uppercase tracking-widest">Rot Z (Yaw)</span>
                            <span id="gz" class="text-2xl md:text-3xl text-white mt-1 sm:mt-2">0.00</span>
                        </div>
                    </div>
                </div>
            </div>
        </div>

        <div id="graficas" class="tab-content">
            <h3 class="text-2xl font-bold text-white mb-6 border-b border-slate-700 pb-2">Análisis de Perfil de Vuelo</h3>
            <div class="bg-slate-800/50 p-4 md:p-6 rounded-2xl border border-slate-700 shadow-lg backdrop-blur-sm">
                <h4 class="text-utec-gold text-xs md:text-sm uppercase tracking-widest font-bold mb-3 md:mb-4">Perfil de Altitud (m)</h4>
                <div class="h-48 md:h-72 w-full relative">
                    <canvas id="altChart"></canvas>
                </div>
            </div>
        </div>

        <div id="gps" class="tab-content">
            <div class="flex flex-col items-center justify-center h-64 text-slate-500 bg-slate-800/20 rounded-2xl border border-dashed border-slate-700 p-6 text-center">
                <span class="text-5xl md:text-6xl mb-4 opacity-50">🛰️</span>
                <h3 class="text-lg md:text-xl font-bold text-slate-400">Módulo GPS pendiente</h3>
                <p class="text-sm mt-2">Próximamente: Integración espacial con coordenadas en vivo.</p>
            </div>
        </div>

        <div id="config" class="tab-content">
            <div class="flex flex-col items-center justify-center h-64 text-slate-500 bg-slate-800/20 rounded-2xl border border-dashed border-slate-700 p-6 text-center">
                <span class="text-5xl md:text-6xl mb-4 opacity-50">⚙️</span>
                <h3 class="text-lg md:text-xl font-bold text-slate-400">Panel de Calibración</h3>
                <p class="text-sm mt-2">Próximamente: Ajuste de offset y presión a nivel del mar local.</p>
            </div>
        </div>

    </main>

    <script>
        // --- Lógica de Pestañas ---
        function switchTab(tabId) {
            document.querySelectorAll('.tab-content').forEach(el => el.classList.remove('active'));
            document.getElementById(tabId).classList.add('active');
            
            document.querySelectorAll('.nav-btn').forEach(btn => {
                btn.classList.remove('bg-utec-blue', 'text-white', 'shadow-lg');
                btn.classList.add('text-slate-400');
            });
            let activeBtn = document.getElementById('btn-' + tabId);
            activeBtn.classList.remove('text-slate-400');
            activeBtn.classList.add('bg-utec-blue', 'text-white', 'shadow-lg');
        }

        // --- Configuración de Gráfica (Chart.js) ---
        const ctxAlt = document.getElementById('altChart').getContext('2d');
        const altChart = new Chart(ctxAlt, {
            type: 'line',
            data: {
                labels: [], 
                datasets: [{
                    label: 'Altitud',
                    data: [], 
                    borderColor: '#D59F0F', 
                    backgroundColor: 'rgba(213, 159, 15, 0.15)',
                    borderWidth: 3,
                    fill: true,
                    pointRadius: 0, 
                    tension: 0.3
                }]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                animation: false,
                scales: {
                    y: { 
                        grid: { color: 'rgba(51, 65, 85, 0.5)' }, 
                        ticks: { color: '#94a3b8', font: {family: 'Roboto Mono'} } 
                    },
                    x: { display: false } 
                },
                plugins: { legend: { display: false } },
                layout: { padding: 0 }
            }
        });

        // --- Bucle de Actualización de Datos ---
        let tiempo = 0;
        const maxPuntosGrafica = window.innerWidth < 768 ? 30 : 60; // Menos puntos en celular para no saturar

        async function obtenerDatos() {
            try {
                // Pedimos los datos a la API de Flask
                const respuesta = await fetch('/api/datos');
                const data = await respuesta.json();
                
                // 1. Actualizar números en el Dashboard
                document.getElementById('temp').innerText = data.temp.toFixed(2);
                document.getElementById('pres').innerText = data.pres.toFixed(2);
                document.getElementById('alt').innerText  = data.alt.toFixed(2);
                
                document.getElementById('ax').innerText = data.ax.toFixed(2);
                document.getElementById('ay').innerText = data.ay.toFixed(2);
                document.getElementById('az').innerText = data.az.toFixed(2);

                document.getElementById('gx').innerText = data.gx.toFixed(2);
                document.getElementById('gy').innerText = data.gy.toFixed(2);
                document.getElementById('gz').innerText = data.gz.toFixed(2);

                // 2. Actualizar Gráfica de Altitud
                altChart.data.labels.push(tiempo++);
                altChart.data.datasets[0].data.push(data.alt);
                
                // Efecto de "rodillo" para que la gráfica no se apriete
                if (altChart.data.labels.length > maxPuntosGrafica) {
                    altChart.data.labels.shift();
                    altChart.data.datasets[0].data.shift();
                }
                altChart.update();

            } catch (error) {
                console.error("Fallo en telemetría:", error);
            }
        }

        // Ejecutar la actualización cada 300ms
        setInterval(obtenerDatos, 300); 
    </script>
</body>
</html>
"""

# ==========================================
# RUTAS DE LA API (FLASK)
# ==========================================
@app.route('/')
def index():
    return render_template_string(HTML_TEMPLATE)

@app.route('/api/datos')
def api_datos():
    return jsonify(datos_sensor)

if __name__ == '__main__':
    # Lanzar el servidor web accesible en la red local
    app.run(debug=True, host='0.0.0.0', port=5000, use_reloader=False)