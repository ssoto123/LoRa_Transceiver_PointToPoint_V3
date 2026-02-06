# Comunicación LoRa Punto a Punto (P2P) con Encapsulamiento Manual
**Asignatura:** Sistemas de Sensores | Maestría IoT  
**Docente:** MGTI. Saul Isai Soto Ortiz  
**Plataforma:** Heltec WiFi LoRa 32 V3 (ESP32-S3 + SX1262)

## 📖 Descripción del Proyecto
Este proyecto demuestra cómo implementar una capa de enlace de datos básica sobre la capa física LoRa. A diferencia de ejemplos simples que envían texto plano ("Hola Mundo"), este código implementa un **Protocolo de Comunicación** manual que incluye:
* **Direccionamiento:** Origen (Remitente) y Destino.
* **Identificación:** ID secuencial de mensaje.
* **Longitud:** Control de tamaño del payload.
* **Integridad:** Verificación básica de recepción.

El objetivo es simular cómo funcionan los protocolos industriales encapsulando y desencapsulando tramas de bytes manualmente.

---

## 🛠️ Requisitos de Hardware
* **Placa:** Heltec WiFi LoRa 32 **V3.1** (Chip ESP32-S3 + Radio SX1262).
    * *Nota: NO compatible con Heltec V2 (SX1276) sin modificar la librería.*
* Cable USB-C de datos.
* Antena LoRa (915MHz para América).

---

## ⚙️ Configuración del Entorno (Arduino IDE) - ¡CRÍTICO!

Para evitar errores de compilación (`fatal error`, `RadioLib.h not found`, etc.), sigue estos pasos al pie de la letra.

### 1. Instalación de Tarjetas (Board Manager)
**IMPORTANTE:** No utilices el paquete antiguo de "Heltec". Usa el oficial de Espressif.

1.  Abre Arduino IDE -> **Preferencias**.
2.  En "Gestor de URLs adicionales", pega:
    `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3.  Ve a **Herramientas** -> **Placa** -> **Gestor de Tarjetas**.
4.  Busca `esp32` (por Espressif Systems).
5.  Instala la versión **2.0.17** (Recomendada por estabilidad) o **3.0.X**.

### 2. Selección de la Placa
En el menú **Herramientas**:
* **Placa:** `Heltec WiFi LoRa 32 V3`
* **USB CDC On Boot:** `Enabled` (¡Fundamental para ver el monitor serie!)
* **Upload Speed:** `921600`

### 3. Instalación de Librerías
Usa el Gestor de Librerías (`Ctrl` + `Shift` + `I`) e instala **EXACTAMENTE** estas versiones:

| Librería | Autor | Propósito |
| :--- | :--- | :--- |
| **RadioLib** | *Jan Gromeš* | Manejo del chip de radio SX1262. |
| **ESP8266 and ESP32 OLED driver for SSD1306 displays** | *ThingPulse* | Manejo de la pantalla OLED. |

> ⚠️ **Advertencia:** Si tienes instalada una librería llamada `ESP8266_Oled_Driver_for_SSD1306_display` (versión antigua), **BÓRRALA** de tu carpeta `Documents/Arduino/libraries`. Causa conflictos graves de compilación.

---

## 📡 Estructura del Paquete (El "Protocolo")

Cada vez que enviamos datos, construimos un array de bytes (`bufferPaquete`) con la siguiente estructura:

| Byte 0 | Byte 1 | Byte 2 | Byte 3 | Byte 4...N |
| :---: | :---: | :---: | :---: | :--- |
| **Destino** | **Remitente** | **ID Msj** | **Largo** | **Payload (Mensaje)** |
| `0xC1` | `0xD3` | `0-255` | `N` | "ON", "OFF"... |

* **Filtrado:** El receptor lee el `Byte 0`. Si no coincide con su dirección local (`dir_local`) ni es una dirección de broadcast (`0xFF`), descarta el paquete silenciosamente.

---

## ❓ Solución de Problemas Comunes

**1. Error: `GEOMETRY_128_64 was not declared`**
* **Causa:** Conflicto de librerías de pantalla. Tienes una versión obsoleta instalada.
* **Solución:** Borra la carpeta de la librería vieja en `Documents/Arduino/libraries` o usa el constructor simple en el código: `SSD1306Wire display(0x3c, 17, 18);`.

**2. El Monitor Serie no muestra nada**
* **Causa:** La configuración USB del ESP32-S3 no está activa.
* **Solución:** Ve a Herramientas -> **USB CDC On Boot** -> Selecciona **Enabled**.

**3. Error `RadioLib.h: No such file`**
* **Causa:** Falta instalar la librería.
* **Solución:** Instala `RadioLib` desde el gestor.

**4. Pantalla negra o "Radio Fallo"**
* **Causa:** El pin VEXT no se activó correctamente.
* **Solución:** Asegúrate de que el código incluya la secuencia de encendido del pin 21 (`VEXT_PIN`) en el `setup()`.
