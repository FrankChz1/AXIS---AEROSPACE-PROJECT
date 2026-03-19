# AXIS — Aerospace Project  
Sistema de telemetría, comunicación y visualización para misión aeroespacial experimental

## Descripción general

**AXIS — Aerospace Project** es un proyecto orientado al desarrollo de un sistema integral de adquisición, transmisión y visualización de datos para una misión aeroespacial experimental, como un **CanSat**, un prototipo de satélite de pequeña escala o una plataforma embarcada de prueba.

El proyecto está dividido en tres módulos principales:

- **dashboard**: interfaz en Python para visualizar y monitorear la información recibida.
- **comVuelo**: programa embarcado en el módulo de vuelo, encargado de adquirir, procesar y transmitir datos.
- **comTerrestre**: programa de la estación terrestre, encargado de recibir la telemetría proveniente del módulo de vuelo y ponerla a disposición del sistema de monitoreo.

La finalidad del proyecto es construir una arquitectura funcional que permita establecer comunicación entre un sistema embarcado y una estación en tierra, logrando supervisión en tiempo real, organización de telemetría y una base sólida para futuras mejoras como almacenamiento, alarmas, análisis y control.

---

## Objetivo del proyecto

El objetivo principal de **AXIS** es desarrollar una solución tecnológica capaz de:

- captar datos desde un sistema embarcado,
- transmitir esos datos hacia una estación terrestre,
- procesarlos de forma confiable,
- y mostrarlos mediante una interfaz clara y útil para el operador.

Este proyecto busca simular o implementar el flujo típico de una misión aeroespacial experimental:

1. **adquisición de datos en vuelo**,  
2. **envío de telemetría**,  
3. **recepción en tierra**,  
4. **visualización y monitoreo en un dashboard**.

En términos prácticos, se quiere lograr una plataforma que permita observar el comportamiento de la misión y tomar decisiones a partir de la información transmitida.

---

## ¿Qué se quiere lograr?

Con este proyecto se busca construir una solución modular y escalable que permita:

- monitorear variables importantes del sistema en tiempo real,
- validar la comunicación entre la plataforma de vuelo y la estación terrestre,
- centralizar la información en una interfaz visual,
- facilitar pruebas de integración de hardware y software,
- y sentar las bases para una futura misión más robusta.

Dependiendo del hardware y sensores integrados, el sistema puede llegar a mostrar variables como:

- temperatura,
- humedad,
- presión,
- altitud estimada,
- estado del enlace,
- intensidad de señal,
- voltaje de batería,
- estado de sensores,
- eventos de transmisión,
- marcas de tiempo.

El proyecto también tiene valor académico y de ingeniería, ya que integra conocimientos de:

- programación embebida,
- comunicación serial o inalámbrica,
- adquisición de datos,
- visualización de información,
- integración de sistemas,
- y arquitectura de software aplicada a entornos aeroespaciales experimentales.

---

## Arquitectura general del sistema

El sistema sigue una arquitectura de tres bloques principales:

### 1. Módulo de vuelo (`comVuelo`)
Este módulo representa el sistema embarcado.  
Su función principal es:

- leer datos de sensores o variables del sistema,
- procesarlos o empaquetarlos,
- y transmitirlos hacia la estación terrestre.

Este componente constituye la fuente principal de telemetría.

### 2. Estación terrestre (`comTerrestre`)
Este módulo representa el receptor en tierra.  
Su función es:

- recibir la información enviada desde el módulo de vuelo,
- validarla o interpretarla,
- y reenviarla al sistema de visualización o dejarla lista para su análisis.

Es el puente entre la telemetría recibida y la interfaz del operador.

### 3. Dashboard (`dashboard`)
Este módulo es la capa de visualización del sistema.  
Su función es:

- mostrar los datos de manera entendible,
- facilitar el monitoreo del estado de la misión,
- organizar variables relevantes,
- y mejorar la interacción del operador con la información.

---

## Estructura del repositorio

```text
AXIS---AEROSPACE-PROJECT/
├── dashboard/
│   ├── main.py
│   └── venv/              # entorno virtual local (no debe subirse)
│
├── comVuelo/
│   └── comVuelo.ino
│
├── comTerrestre/
│   └── comTerrestre.ino
│
├── .gitignore
└── README.md
