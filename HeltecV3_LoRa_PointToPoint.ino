/*
 * ---------------------------------------------------------------------------
 * ASIGNATURA: SISTEMAS DE SENSORES | MAESTRÍA IOT
 * PLATAFORMA: Heltec WiFi LoRa 32 V3 (ESP32-S3 + SX1262)
 * AUTOR: MGTI. Saul Isai Soto Ortiz
 * * OBJETIVO: 
 * Entender "a bajo nivel" cómo se construye un paquete de datos.
 * En lugar de enviar texto plano, creamos una estructura (Protocolo)
 * para saber de quién viene el mensaje y para quién es.
 * ---------------------------------------------------------------------------
 */

#include <RadioLib.h>
#include <Wire.h>
#include "SSD1306Wire.h"

// ==========================================
// CONFIGURACIÓN DE HARDWARE (HELTEC V3)
// ==========================================
// El módulo LoRa SX1262 tiene conexiones internas específicas en esta placa.
// NSS: 8, DIO1: 14, RST: 12, BUSY: 13
SX1262 radio = new Module(8, 14, 12, 13);

// Pantalla OLED: Dirección 0x3C, SDA: 17, SCL: 18
// Nota: Usamos el constructor simple para evitar conflictos de librerías.
SSD1306Wire display(0x3c, 17, 18);

#define VEXT_PIN 21 // "Interruptor" general de energía para pantalla y LoRa
#define LED_PIN  35 

// ==========================================
// 1. CONFIGURACIÓN LORA (EL "CAMINO")
// ==========================================
// Imaginemos que esto es sintonizar una estación de radio específica.
// Todos deben tener EXACTAMENTE la misma configuración para escucharse.
#define FREQUENCY     915.0  // MHz (Frecuencia libre en América)
#define BANDWIDTH     125.0  // kHz (Ancho de la carretera)
#define SPREAD_FACTOR 8      // Velocidad de habla (7=Rápido/Corto, 12=Lento/Lejos)
#define CODING_RATE   5      // Protección contra ruido (4/5)

// ==========================================
// 2. IDENTIDAD (EL "PROTOCOLO")
// ==========================================
byte dir_local   = 0xD3; // MI NOMBRE (Hexadecimal)
byte dir_destino = 0xC1; // A QUIÉN LE HABLO

byte id_msjLoRa  = 0;    // Número de ticket (para saber si perdí alguno)
String paqueteEnv = "";  // El contenido real (Payload)

// ==========================================
// 3. VARIABLES DE GESTIÓN (BUFFER)
// ==========================================
// El SX1262 requiere que preparemos el paquete en un array antes de enviarlo.
byte bufferPaquete[256]; // Nuestra "caja" de envío

// Variables para "desempaquetar" lo que recibimos
byte dir_envio     = 0; // ¿Para quién dice la carta que es?
byte dir_remite    = 0; // ¿Quién la firmó?
String paqueteRcb  = "";
byte paqRcb_ID     = 0;
byte paqRcb_Estado = 0; // Semáforo: 1=Aceptado, 2=Corrupto, 3=No es para mí

// Bandera de interrupción (El "Timbre" de la puerta)
volatile bool paqueteRecibidoFlag = false;

// ==========================================
// 4. TEMPORIZACIÓN (EVITAR CAOS)
// ==========================================
boolean serial_msj = true;
String sensorEstado = "ON"; 

long tiempo_antes     = 0;
long tiempo_intervalo = 6000; // Enviar cada 6 segundos
// Añadimos un tiempo aleatorio extra (Random) para que si dos placas
// encienden a la vez, no hablen "al mismo tiempo" eternamente.
long tiempo_espera = tiempo_intervalo + random(3000);

// Esta función se ejecuta AUTOMÁTICAMENTE cuando llega un mensaje
// Es como si alguien tocara el timbre de tu casa.
#if defined(ESP8266) || defined(ESP32)
  ICACHE_RAM_ATTR
#endif
void setFlag(void) {
  paqueteRecibidoFlag = true; // ¡Alguien tocó el timbre!
}

void setup() {
  Serial.begin(115200);

  // --- PASO 0: DESPERTAR AL HARDWARE ---
  // En la Heltec V3, si no encendemos VEXT, los sensores están muertos.
  pinMode(VEXT_PIN, OUTPUT);
  digitalWrite(VEXT_PIN, LOW); // LOW = Encendido (Lógica inversa a veces)
  delay(100); 
  digitalWrite(VEXT_PIN, HIGH); 
  
  pinMode(LED_PIN, OUTPUT);

  // --- PASO 1: PANTALLA ---
  display.init();
  display.flipScreenVertically();
  display.setFont(ArialMT_Plain_10);
  display.clear();
  display.drawString(0, 0, "Sistemas de Sensores");
  display.drawString(0, 10, "Iniciando Radio...");
  display.display();

  // --- PASO 2: RADIO LORA ---
  // Asignamos los pines SPI manualmente para el ESP32-S3
  SPI.begin(9, 11, 10, 8); // SCK, MISO, MOSI, SS

  Serial.print(F("[SX1262] Iniciando... "));
  int state = radio.begin(FREQUENCY, BANDWIDTH, SPREAD_FACTOR, CODING_RATE);
  
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("Exito!"));
    display.drawString(0, 20, "Radio OK. Esperando...");
  } else {
    Serial.print(F("Fallo, codigo "));
    Serial.println(state);
    display.drawString(0, 20, "FALLO DE RADIO");
    display.display();
    while (true); // Si falla la radio, nos detenemos aquí.
  }
  display.display();

  // Configurar la interrupción: "Avísame en el pin DIO1 cuando llegue algo"
  radio.setDio1Action(setFlag);

  // MODO ESCUCHA ACTIVO: Dejamos la radio con la oreja puesta.
  radio.startReceive(); 
}

void loop() {
  // -------------------------------------------------------
  // ROL DE EMISOR (Hablar)
  // -------------------------------------------------------
  if ((millis() - tiempo_antes) >= tiempo_espera) {
    
    // 1. Simulación de lectura de sensor
    sensor_revisa(); 
    paqueteEnv = sensorEstado;
    
    // 2. Empaquetar y enviar la carta
    envia_lora(dir_destino, dir_local, id_msjLoRa, paqueteEnv);
    
    // 3. Feedback para el humano
    id_msjLoRa++;
    if (serial_msj) {
      Serial.print("--> Enviando Paquete ID: "); Serial.println(id_msjLoRa-1);
    }
    
    // Reiniciamos el cronómetro
    tiempo_antes = millis(); 
    tiempo_espera = tiempo_intervalo + random(3000); 
    
    // Parpadeo LARGO = He transmitido
    digitalWrite(LED_PIN, HIGH); delay(100); digitalWrite(LED_PIN, LOW);
  }

  // -------------------------------------------------------
  // ROL DE RECEPTOR (Escuchar)
  // -------------------------------------------------------
  if (paqueteRecibidoFlag) {
    // Si entramos aquí, es porque sonó el timbre (interrupción)
    paqueteRecibidoFlag = false; // Bajamos la bandera

    // Descargamos los datos del chip al buffer
    int state = radio.readData(bufferPaquete, radio.getPacketLength());

    if (state == RADIOLIB_ERR_NONE) {
      // Analizamos el contenido (Desencapsulamiento)
      recibe_lora(radio.getPacketLength());

      // Solo mostramos si el mensaje es válido y PARA NOSOTROS
      if (serial_msj && paqRcb_Estado == 1) {
        Serial.print("Recibido de 0x"); Serial.print(dir_remite, HEX);
        Serial.print(": "); Serial.println(paqueteRcb);
        
        // Mostrar métricas de calidad de señal
        // RSSI: Fuerza de señal (cerca de -40 es fuerte, -120 es límite)
        Serial.print("RSSI: "); Serial.println(radio.getRSSI());

        display.clear();
        display.drawString(0, 0, "RX de: 0x" + String(dir_remite, HEX));
        display.drawString(0, 15, "Msg: " + paqueteRcb);
        display.drawString(0, 30, "RSSI: " + String(radio.getRSSI()) + " dBm");
        display.display();
      }
      
      // Parpadeo CORTO = He recibido
      digitalWrite(LED_PIN, HIGH); delay(50); digitalWrite(LED_PIN, LOW);
    }

    // CRÍTICO: Después de recibir, la radio se duerme. 
    // Hay que decirle explícitamente "Vuelve a escuchar".
    radio.startReceive();
  }
  
  delay(10); // Pequeño respiro para la CPU
}

/*
 * ---------------------------------------------------------------------------
 * FUNCIÓN: envia_lora (El Cartero)
 * EXPLICACIÓN: Construye el paquete byte a byte.
 * Estructura del Sobre: [DESTINO][REMITENTE][ID][LARGO][CONTENIDO...]
 * ---------------------------------------------------------------------------
 */
void envia_lora(byte destino, byte remite, byte paqueteID, String paquete) {
  
  int i = 0;
  // 1. ESCRIBIMOS LA CABECERA (METADATOS)
  bufferPaquete[i++] = destino;        // Byte 0: ¿Para quién es?
  bufferPaquete[i++] = remite;         // Byte 1: ¿Quién soy yo?
  bufferPaquete[i++] = paqueteID;      // Byte 2: Folio del mensaje
  bufferPaquete[i++] = (byte)paquete.length(); // Byte 3: ¿Qué tan largo es el texto?
  
  // 2. ESCRIBIMOS EL CONTENIDO (PAYLOAD)
  for (int j = 0; j < paquete.length(); j++) {
    bufferPaquete[i++] = paquete.charAt(j);
  }
  
  // 3. ENVIAR AL AIRE
  // radio.transmit envía todo el buffer. La función bloquea hasta terminar.
  int state = radio.transmit(bufferPaquete, i);

  if (state != RADIOLIB_ERR_NONE) {
     Serial.println(F("Error transmitiendo (Radio ocupada o fallo)"));
  }

  // IMPORTANTE: Al terminar de hablar, volvemos a escuchar.
  radio.startReceive();
}

/*
 * ---------------------------------------------------------------------------
 * FUNCIÓN: recibe_lora (El Filtro)
 * EXPLICACIÓN: Lee lo que llegó y decide si nos sirve.
 * ---------------------------------------------------------------------------
 */
void recibe_lora(int tamano) {
  if (tamano == 0) return; 
  
  paqueteRcb = ""; 
  int idx = 0;

  // 1. LEER CABECERA
  dir_envio  = bufferPaquete[idx++]; 
  dir_remite = bufferPaquete[idx++]; 
  paqRcb_ID  = bufferPaquete[idx++]; 
  byte len   = bufferPaquete[idx++]; 
  
  // 2. LEER MENSAJE
  while (idx < tamano) {
    paqueteRcb += (char)bufferPaquete[idx++];
  }
  
  // 3. CONTROL DE CALIDAD (Integridad)
  // ¿La longitud que dice la cabecera coincide con lo que leí?
  if (len != paqueteRcb.length()) { 
    paqRcb_Estado = 2; // Error: Paquete roto o incompleto
    return; 
  }
  
  // 4. FILTRO DE PRIVACIDAD (Direccionamiento)
  // ¿Es para mí (dir_local) O es un mensaje de difusión (0xFF)?
  if (dir_envio != dir_local && dir_envio != 0xFF) { 
    paqRcb_Estado = 3; // Ignorado: Es correo ajeno
    return; 
  }
  
  paqRcb_Estado = 1; // ¡Paquete válido y aceptado!
}

void sensor_revisa() {
  // Simulación simple: Alternar estado
  if (sensorEstado == "ON") {
    sensorEstado = "OFF";
  } else {
    sensorEstado = "ON";
  }
}