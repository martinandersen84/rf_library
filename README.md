# Soporte de Frecuencias

La librería soporta las siguientes frecuencias de reloj:
- 4MHz, 8MHz, 16MHz, 32MHz: El timer incrementa cada 1μs
- 24MHz, 48MHz: El timer incrementa cada 0.666μs

Para 24MHz y 48MHz se utilizan prescalers especiales:
- 24MHz: DIV_4 -> 1.5MHz (0.666μs por tick)
- 48MHz: DIV_8 -> 1.5MHz (0.666μs por tick)

Por defecto, la librería mide en ticks del timer y pasa sus umbrales a ticks al compilar; `GetRFTime()` devuelve siempre microsegundos. A 24 y 48 MHz, `RF_RX_US` hace que convierta cada pulso a microsegundos reales al medirlo: ver **Modo de tiempos a 24 y 48 MHz**.

# 📡 Biblioteca RF

## 👤 Autor
Martin Andersen
[IDEAA Lab](http://www.ideaalab.com)

---

## 📜 Licencia

Este proyecto está licenciado bajo la **Licencia MIT**.  
Puedes leer los términos completos en el siguiente enlace:  

[Licencia MIT](https://opensource.org/licenses/MIT)

---

## Contenido

- Recepción RF
- RF Auxiliar
- Emisión RF
---

# 🧮 Recepción RF

## 📌 Índice

- ¿Qué hace esta librería?
- Introducción
  - Formato de la trama de datos
- Configuración de la Librería
  - Selección del Temporizador
  - Modo de tiempos a 24 y 48 MHz
  - Antirebote de Señal
  - Versión del Algoritmo de Decodificación
- Variables
- Funciones
  - Inicialización y Control
  - Estado y Datos
- Uso de la Librería
- Recursos Utilizados

---

## ❓ ¿Qué hace esta librería?
Esta librería permite decodificar señales RF codificadas con encoders como:
- PT2240B
- PT2260
- PT2262
- PT2264

---

## 📖 Introducción
Esta librería utiliza un temporizador interno para contar los pulsos recibidos. Estos pulsos se detectan a través del pin de interrupción externa.

### 🧩 Formato de la trama de datos
Cada trama de datos consta de **24 bits + 1 bit de sincronización**. Cada bit se representa mediante un pulso con el siguiente formato:
- **CERO:** 25% duty del pulso
- **UNO:** 75% duty del pulso
- **SYNC:** 3.125% duty del pulso

Si lo vemos como unidades de tiempo, una trama completa en total suma 128 unidades de tiempo (ut) de la siguiente manera:
Cada bit de datos son 4 ut (24 bits * 4 = 96 ut) y un sync son 32 ut.
- **bit 0:** 1 ut HIGH + 3 ut LOW      |¯|___
- **bit 1:** 3 ut HIGH + 1 ut LOW      |¯¯¯|_
- **bit sync:** 1 ut HIGH + 31 ut LOW  |¯|_______________________________

Cuanto dura una unidad de tiempo depende de: el encoder, el voltaja y la resistencia de oscilación del emisor.
Valores típicos para 1 unidad de tiempo:
- **500uS** nos da una trama de 64mS
- **250uS** nos da una trama de 32mS
- **125uS** nos da una trama de 16mS

Este valor es importante ya que la libreria desecha pulsos de menos de RF_MIN_PULSE para filtrar ruido. Poner un valor muy bajo nos permite recibir tramas mas rapidas, pero tambien capta más ruido. Por el contrario valores mas altos recibe tramas mas lentas pero filtra más ruido.
---

## ⚙️ Configuración de la Librería

### ⏳ Selección del Temporizador
- Por defecto, la librería funciona con **Timer 1**.
- Para usar **Timer 0**, definir `RF_RX_TIMER0` antes de incluir la librería:
  ```c
  #define RF_RX_TIMER0
  ```

### ⏲️ Modo de tiempos a 24 y 48 MHz
A 24 y 48 MHz el timer cuenta ticks de 2/3 µs. Hay dos modos (en el resto de frecuencias, 1 tick = 1 µs y los dos son iguales):

| | Ticks (por defecto) | Exacto (`RF_RX_US`) |
| --- | --- | --- |
| Mide y acumula en | ticks, sin convertir | µs: convierte cada pulso con `RfTicksDiv3()` |
| Umbrales (`RF_MIN_PULSE`, `RF_MANTENIDO_TIME_OUT`) | pasados a ticks al compilar | en µs |
| `GetRFTime()` | µs (convierte al leer) | µs |
| Variables de duración (`HighPulseDuration`, `TotalPulseDuration`, `LastFrameDuration`, `TotalFrameDuration`, `TimeSinceLastValidFrame`) | ticks | µs |
| ROM en el MuRF (PIC16F1455, `murf_cmd_bl`) | 6471 palabras | 6706 palabras (235 más) |

```diff
- ATENCIÓN! Desde diciembre de 2026 el modo por defecto es el de ticks. Antes era el exacto.
```
Si un proyecto a 24 o 48 MHz lee directamente las variables de duración esperando µs, o las compara con constantes propias en µs, hay que definir `RF_RX_US` antes de incluir la librería para que siga igual:
```c
#define RF_RX_US
#include "rf_library/rf_rx.c"
```
Si solo usa `GetRFTime()`, no hace falta tocar nada: sigue dando µs. `RF_RX_TICKS`, el define que activaba el modo ticks cuando no era el de por defecto, se sigue aceptando y no cambia nada (con `RF_RX_US` da error).

- Los dos modos reciben igual. Los decodificadores comparan proporciones entre la parte alta y el pulso entero, que no dependen de la unidad, y los umbrales absolutos (el pulso mínimo, que sale de `RF_TRAMA_MINIMA`, y el tiempo de `RFmantenido`) se pasan a ticks al compilar (×3/2): como mucho cambian en 1 tick (con `RF_TRAMA_MINIMA` por defecto, el pulso mínimo da exactamente lo mismo). Probado en un MuRF real: el modo ticks suelta `RFmantenido` igual que el exacto y decodifica igual o mejor (con tramas de 24 ms, en el límite, a veces sí; el exacto, no).
- El modo ticks gasta menos CPU en cada flanco y su tiempo es incluso algo más preciso, porque convierte una sola vez la suma en vez de redondear cada pulso.
- `GetRFTime()` devuelve µs en los dos modos. En el de ticks convierte al leer, con `RfTicksDiv3()`; CCS no compila las funciones a las que no se llama, así que esa conversión solo ocupa ROM si el proyecto usa `GetRFTime()` (y entonces ocupa casi lo mismo que el exacto: en el MuRF, 6707 palabras).
- Para leer directamente las variables de duración sin depender del modo, `RF_UNITS_TO_US(x)` las pasa a µs (con `RF_RX_US` no hace nada), y `RF_US_TO_UNITS(us)` pasa una constante propia en µs a la unidad de la librería al compilar, para compararla sin convertir nada.

### ⏱️ Antirebote de Señal
```diff
- ATENCIÓN! Es la funcion `AnalizarRF()` cuando detecta una coincidencia la que establece `RFmantenido = true`. Si no se usa la librería `rf_rx_aux.c`, la variable `RFmantenido` no se activa automáticamente. Si se quiere usar se debe activarse manualmente cuando se reciba una señal válida.
```

Un mando a distancia o emisor envía la trama de datos repetidas veces, una a continuación de la siguiente. Para evitar una activación por cada trama de datos recibida, la variable `RFmantenido` cambia a `true`, y cuando se deja de recibir esa trama, el valor cambia a `false`. Debido a posibles errores en la transmisión o recepción, a veces se pierde una trama intermedia, pero no indica que la señal se haya dejado de recibir. Al igual que con un pulsador, podemos aplicar un "antirebote" que contempla pequeños vacíos de señal sin que `RFmantenido` cambie a `false`.

Si queremos una respuesta rápida pero propensa al ruido, establecer el tiempo de antirebote bajo (duración de 2-3 tramas completas). Esto puede provocar que una única trama enviada pueda ser interpretada como varias si se pierde alguna trama intermedia.

Si preferimos una respuesta más fiable pero menos ágil, podemos establecer este tiempo más alto (duración de 5-10 tramas, por ejemplo). Pequeños cortes en la trama no afectarían a la variable `RFmantenido`, pero esta variable tardaría más en volver a `false` cuando la señal recibida se apague.

- Para modificar este tiempo, definir `RF_MANTENIDO_TIME_OUT` con el valor deseado en milisegundos:
  ```c
  #define RF_MANTENIDO_TIME_OUT 500
  ```

### 🔄 Algoritmo de Decodificación
Hay dos decodificadores. Por defecto se usa **V2**; para usar **V3**, definir antes de incluir la librería:
```c
#define RF_DECODE_V3
```

| | V2 (por defecto) | V3 |
|---|---|---|
| Cómo funciona | El SYNC marca el inicio; la trama se entrega al llegar el bit 24 | Los bits entran en un registro con un bit centinela; al llegar un SYNC se acepta solo si entraron exactamente 24 bits |
| Cuándo entrega la trama | Al acabar el bit 24 | Al acabar el SYNC siguiente (~32α después, unos 11 ms con α = 350 µs) |
| Última trama de cada pulsación | Se recibe | Se pierde (su SYNC final no tiene un flanco detrás que lo cierre) |
| Ruido sin mando, simulador (3 pruebas de 3000 pulsos aleatorios) | 3–15 tramas falsas por prueba | 0–7 tramas falsas por prueba |
| Ruido sin mando, receptor real (1 minuto) | 2,0 tramas falsas por segundo | 2,5 tramas falsas por segundo |
| Pico de ruido dentro de una trama | Puede dar un código equivocado | Descarta la trama |
| Ciclos por pulso (media / máx.) | 110 / 140 | 101 / 127 |
| ROM / RAM | referencia | +6 palabras / +4 bytes |

V2 da la respuesta más rápida (sirve para reaccionar con una sola trama). Con ruido sintético V3 dejaba pasar menos tramas falsas, pero con el ruido de un receptor real deja pasar las mismas o más, y entrega la trama una más tarde: no compensa. Medido con un 16F1825 a 32 MHz, en el simulador de MPLAB X y en placa (ver **Ruido y validación de tramas**).

Las versiones V0 y V1 se quitaron en diciembre de 2026. V0 era la que menos ruido dejaba pasar, pero tardaba unos 1760 ciclos por pulso (16 veces más que V2) y no recibía nada con variaciones de ±170 µs en los pulsos. V1 dejaba pasar el mismo ruido que V2 y además entregaba la trama una más tarde, como V3. Definir `RF_DECODE_V0` o `RF_DECODE_V1` da un error de compilación.

### 🧹 Ruido y validación de tramas
Ningún decodificador puede distinguir siempre el ruido de una trama: un receptor sin señal saca ruido continuamente, y de vez en cuando ese ruido forma una trama válida aleatoria. La librería no la descarta para no retrasar la respuesta.

Medido en placa (16F1825 a 32 MHz con un receptor de 433 MHz sin señal): el ruido mete unos 5200 flancos por segundo, con pulsos de 120–150 µs de mediana, y `DataReady()` entrega unas **2 tramas falsas por segundo**, cada una con un código distinto. En 10 minutos de ruido (más de 1100 tramas falsas) no salieron nunca dos iguales seguidas, mientras que un mando real repite el mismo código en cada trama (unas 17 por segundo con α ≈ 520 µs).

Por eso, si la aplicación necesita seguridad, debe aceptar una trama solo cuando llega dos veces seguida igual (comparando `Recibido` con `RecibAnterior`): con eso desaparecen todas las tramas falsas y la respuesta solo se retrasa una trama. `AnalizarRF()` además solo da coincidencia con mandos grabados, y nunca con posiciones de EEPROM vacías, pero con 2 códigos aleatorios por segundo, fiarse de una sola trama acabará dando alguna coincidencia falsa de vez en cuando.

**Carga de CPU de la recepción** con ese ruido (vueltas del bucle principal comparadas con el RF apagado; incluye la interrupción y `DataReady()`):

| Configuración | Carga |
|---|---|
| V2 o V3 con `RF_RX_TIMER0` | 10,5 % |
| V2 con Timer1 (por defecto) | 8,3 % |
| V2 con `RF_RX_TIMER0` y `RF_RX_FIFO` | 17,4 % |
| Recibiendo un mando (la señal tapa el ruido) | ~5 % |

Con Timer0, unos 2 puntos son del desbordamiento del timer, que salta cada 256 µs aunque no haya señal. En el simulador, cada flanco cuesta 85–90 ciclos de interrupción sin cola y 124–130 con ella (con Timer1, 96–103 y 131–138).

### 📥 Cola de flancos (`RF_RX_FIFO`)
Por defecto la interrupción guarda solo el último flanco, así que el bucle principal tiene que llamar a `DataReady()` más a menudo que la parte más corta de un pulso (α, unos 350 µs): si tarda más, se pierden las tramas. Con `RF_RX_FIFO` la interrupción guarda los flancos en una cola y `DataReady()` los procesa todos de golpe, así que el bucle puede tardar mucho más:
```c
#define RF_RX_FIFO
#define RF_FIFO_SIZE 16		//opcional, potencia de 2; 3 bytes de RAM por flanco
```
Con 16 flancos y α = 350 µs se reciben todas las tramas aunque el bucle tarde hasta 10 ms en volver a llamar a `DataReady()` (sin la cola, menos de 0,3 ms). Con V3 el margen es menor, porque la trama se entrega en mitad de la siguiente: con 3 ms no pierde ninguna y con 8 ms ya pierde alguna. Si la cola se llena, se descarta lo recibido y se vuelve a sincronizar con el siguiente flanco de subida.

La cola tiene un coste: con el ruido de un receptor real sube la carga de CPU del 10,5 % al 17,4 % (ver la tabla de **Ruido y validación de tramas**). Usarla solo si el bucle principal no puede llamar a `DataReady()` cada menos de 0,3 ms.

---

## 📊 Variables
- `rfBuffer`: Buffer de recepción que almacena los valores recibidos.
- Comprobar `rfBuffer` solo cuando `DataReady()` devuelva `TRUE`.

---

## 🔧 Funciones

### 🚀 Inicialización y Control
- `EncenderRF()`: Activa la recepción RF y las interrupciones.
- `ApagarRF()`: Desactiva la recepción RF y las interrupciones.
- `RestartRFmantenido()`: Reinicia temporizador que cuenta el tiempo sin haber recibido señal. Normalmente solo de uso interno, pero si estamos en una funcion que bloquea el programa durante un tiempo sin recibir señal y no queremos que se reinicie RFmantenido podemos llamarla para que reinicie el contador.
- `LimpiarRF()`: Reinicia las variables de tiempos y buffer. Normalmente solo de uso interno.
- `RF_Resync()`: Descarta la trama a medias, vacía la cola de flancos y vuelve a esperar un flanco de subida. Llamarla después de tener las interrupciones desactivadas un rato (escribir en EEPROM, enviar datos a tiras WS2812...), porque si en ese rato llegan flancos la librería puede quedar contando la parte baja como alta. `EncenderRF()` y las funciones de `rf_rx_aux.c` que graban en EEPROM ya la llaman.

### 📡 Estado y Datos
- `DataReady()`: Devuelve `TRUE` cuando se ha recibido una trama completa.
- `GetRFTime()`: Devuelve el tiempo (`int32`) en microsegundos de la última trama completa, en los dos modos de tiempos.

---

## 📝 Uso de la Librería

1. Inicializar la librería llamando a `EncenderRF()`.
2. En el bucle principal, comprobar constantemente `DataReady()`. Cuando devuelva `TRUE`, se puede leer `rfBuffer`.

```c
if(DataReady() == TRUE){
    // Datos recibidos disponibles en rfBuffer
    ... ejecutar acciones
}
```

---

## 🖥️ Recursos Utilizados
- Utiliza **Timer 1** por defecto, o **Timer 0** si se define `RF_RX_TIMER0`.
- Utiliza la **interrupción externa** para la captura de datos.

---

# 🛠️ Librería Auxiliar de Recepción RF

## Índice

- Que hace esta libreria?
- Introduccion
- Como se almacenan los mandos
- Configuracion de la libreria
- Variables
- Funciones
  - Comparacion y analisis
  - Almacenamiento
  - Recuperacion y gestion de memoria
- Simulación de Pulsación de Botón

## ❓ ¿Qué hace esta librería?

Esta librería complementa `rf_rx.c`, proporcionando funciones para gestionar y almacenar mandos RF en memoria EEPROM. Su propósito principal es permitir el emparejamiento de un mando con el receptor, almacenando su dirección en memoria y comparando las señales recibidas para activar únicamente los mandos previamente almacenados.

### Características principales:

- 📥 Leer y almacenar mandos en la EEPROM.
- ✅ Verificar si una trama recibida corresponde a un mando almacenado.
- 🔄 Gestionar bloques de direcciones en EEPROM para redundancia o respaldo.
- 🖨️ Mostrar información de datos recibidos o almacenados a través del puerto serie.

---

## 📖 Introducción

Los mandos a distancia envían una trama de datos de **24 bits + 1 bit de sincronización**, que es decodificada por la librería `rf_rx.c`. La trama contiene:

- **Bits de dirección:** Parte fija que identifica el mando.
- **Bits de datos:** Parte variable que indica el estado de los botones.

Dependiendo del tipo de mando y su codificación, los bits de dirección y datos pueden tener distintas longitudes.

📌 **Opciones de almacenamiento:**

1. **Almacenar solo la dirección** del mando ya que los datos los podemos deducir de la trama recibida. Esto solo es posible si sabemos el tipo de mando que está emitiendo la señal.
2. **Almacenar la trama completa para cada canal**, si entendemos **mando** como **contenedor de canales** creamos un "mando virtual" donde cada canal almacena la trama completa. Esto nos permite no saber el formato de los datos recibidos, el conjunto de 24 bits de un pulsador será diferente al conjunto de 24 bits de otro pulsador del mismo mando, o incluso de un mando diferente.

Ejemplo:

```c
MemRF[Mando]        // Almacena solo la dirección (2 bytes en total)
MemRF[Mando][Canal] // Almacena la trama completa (3 bytes por canal)
```

---

## 📂 Métodos de almacenamiento

### 🔑 Dirección del mando

Se almacena solo la dirección, y los canales se deducen dinámicamente.

```c
MemRF[3]  // Tres mandos almacenados
MemRF[0]: [M1]
MemRF[1]: [M2]
MemRF[2]: [M3]
```

### 🗄️ Trama completa

Cada canal se almacena como una trama de datos completa.

```c
MemRF[3][4]  // Tres mandos con 4 canales cada uno
MemRF	 [x][0]		 [x][1]		 [x][2]		 [x][3]
[0][y]:	[M1/Ch1]	[M1/Ch2]	[M1/Ch3]	[M1/Ch4]
[1][y]:	[M2/Ch1]	[M2/Ch2]	[M2/Ch3]	[M2/Ch4]
[2][y]:	[M3/Ch1]	[M3/Ch2]	[M3/Ch3]	[M3/Ch4]

MemRF[5][1]  // Cinco mandos de 1 canal cada uno
MemRF	[x][0]
[0][0]: [M1/Ch1]
[1][0]: [M2/Ch1]
[2][0]: [M3/Ch1]
[3][0]: [M4/Ch1]
[4][0]: [M5/Ch1]
```

---

## ⚙️ Configuración de la librería

- 📌 **Dependencia:** Requiere `rf_rx.c`.
- 📍 **Dirección de inicio en EEPROM:**
  ```c
  #define POS_MEM_MANDOS_START_RF 10
  ```
- 📦 **Cantidad máxima de mandos:**
  ```c
  #define NUM_MANDOS_RF 3
  ```
- 🔢 **Número de canales por mando** (si se almacenan individualmente):
  ```c
  #define NUM_CANALES_RF 4
  ```
- 🎚️ **Mandos de 8 canales** (solo con direcciones de 16 bits): los códigos de botón de los mandos de 4 y de 8 canales se solapan, así que hay que elegir la tabla. Por defecto se usa la de 4 canales; para la de 8:
  ```c
  #define RF_MANDO_8CH
  ```
- 🧽 **Posiciones vacías:** `AnalizarRF()` ignora las posiciones de EEPROM sin grabar (`0xFFFFFF`, o `0xFFFF` con direcciones), así que un mando que envíe `FFFFFF` no se acepta si no está grabado.
- ⏱️ **Tras grabar un mando:** mientras se escribe la EEPROM las interrupciones están desactivadas y se pierde la trama que esté llegando; después la recepción se vuelve a sincronizar sola. Para que las tramas que siguen llegando del mismo mando no activen nada al salir del emparejamiento, seguir esperando un rato (por ejemplo 2 s) antes de volver a analizar.

---

## 📊 Variables

- `Recibido`: Última trama de datos recibida.
- `RecibAnterior`: Trama previa, utilizada para comparación y sincronización.
- `MemRF[x] / MemRF[x][y]`: Lista de mandos emparejados almacenados en EEPROM.
- `ButtonMatch[x]`: Indica qué botones fueron activados en cada mando (8 bits, 1 por pulsador).
- `flagSync`: Señala si el sistema está en modo sincronización.
- `SyncStep`: Define el paso actual en el proceso de emparejamiento de múltiples canales.
- `MandoVirtual[x]`: Mando virtual que agrupa varios canales simultáneamente.

---

## 🔧 Funciones

### 🔍 Comparación y análisis

- `AnalizarRF(rfRemote)`: Compara la trama recibida con `MemRF`, guarda coincidencias en `ButtonMatch[]` y devuelve `TRUE` si hay coincidencias.
- `FlancoMantenido()`: Devuelve `MANTENIDO_RISING`, `MANTENIDO_FALLING` o `FALSE` para detectar el inicio y fin de una pulsación de un mando a distancia. Comprobar su valor constantemente en el bucle principal para poder reaccionar a los cambios.

### 💾 Almacenamiento

- `GrabarMando()`: Almacena un mando en la primera posición de EEPROM, desplazando los existentes (el más antiguo se elimina).
- `GrabarMando(rfRemote)`: Igual que la anterior, pero permite definir manualmente los datos a almacenar.
- `GrabarBloqueMandos()`: Guarda todos los canales de un mando a la vez (`MandoVirtual`).
- `GrabarBloqueMandos(rfRemote)`: Variante que permite especificar los datos a grabar.

### 📖 Recuperación y gestión de memoria

- `LeerMandos()`: Carga todos los mandos almacenados en `MemRF` desde EEPROM.
- `BorrarMandos()`: Elimina todos los registros almacenados en EEPROM y limpia `MemRF`.

---

## 🎛️ Detectar la Pulsación de un Botón del Mando

En los mandos a distancia RF, mientras la señal sea recibida, el sistema interpreta que el botón sigue presionado. Una vez que la señal desaparece, se asume que el botón ha sido soltado.

Ver sección **Antirebote de Señal** para ajustar el valor de antirebote y velocidad de respuesta.

Usar este codigo para detectar el inicio y fin de una pulsacion o trama de datos:

```c
switch(FlancoMantenido()){
    case(MANTENIDO_RISING):
        //acaba de empezar a recibirse señal
        ...
        break;
    case(MANTENIDO_FALLING):
        //acaba de dejar de recibirse señal
        ...
        break;
    case(FALSE):
        //no hubo cambio
        ...
        break;
}
```

---

# 📤 Emisión RF

## ❓ ¿Qué hace esta librería?
`rf_tx.c` emite tramas de 24 bits en el formato de los encoders PT2240B, PT2260, PT2262 y PT2264 (ver **Formato de la trama de datos**): 24 bits de 4 ut y un SYNC de 32 ut, 128 ut por trama.

Hay que declarar el pin de salida como `#bit RF_TX` antes de incluir la librería.

## 🔧 Función recomendada

```c
int1 RF_TX_Send(rfRemote Data, int32 FrameUs, int8 Reps);
```

- Emite un SYNC inicial, para que el receptor se enganche desde la primera trama, y después `Reps` tramas de 24 bits + SYNC.
- `FrameUs` es la duración de una trama completa en microsegundos. Admite cualquier valor entre `RF_TX_FRAME_US_MIN` (2560, unidad de 20 µs) y `RF_TX_FRAME_US_MAX` (270000).
- Devuelve `TRUE` si ha emitido y `FALSE` si `FrameUs` está fuera de rango o `Reps` es 0. En ese caso no emite nada.
- Las interrupciones alargan los pulsos: desactívalas antes de llamarla.

```c
disable_interrupts(GLOBAL);
RF_TX_Send(Mando, 32000, 10);	//trama de 32 ms, 10 repeticiones
enable_interrupts(GLOBAL);
```

### ⏱️ Precisión
Cada duración se calcula a partir de `FrameUs`, redondeando al µs más cercano y restando `RF_TX_OVERHEAD_US`, el coste fijo de cada retardo.

Medido con analizador lógico en un PIC12F1840 a 32 MHz, de 16 a 100 ms: todas las tramas salen entre un 0,2 % y un 0,4 % más cortas de lo pedido. Lo que queda es sobre todo la tolerancia del oscilador interno.

`RF_TX_OVERHEAD_US` se calcula a partir de `RF_TX_OVERHEAD_CYCLES` (46 ciclos de instrucción) y del reloj del proyecto. Solo está medido a 32 MHz. Con otro reloj o micro conviene medirlo y, si hace falta, definirlo antes de incluir la librería:
```c
#define RF_TX_OVERHEAD_US 6
```

## ⚠️ Funciones obsoletas y migración
`Send_TX()`, `TX_16mS()`, `TX_32mS()`, `TX_48mS()`, `TX_64mS()` y `Sync_16mS()`…`Sync_64mS()` están obsoletas. En esta versión siguen funcionando igual, pero al compilar muestran un aviso. Se eliminarán en la próxima versión.

| Antes | Ahora |
| --- | --- |
| `Sync_16mS(); TX_16mS(Mando, n);` | `RF_TX_Send(Mando, 16000, n);` |
| `Sync_32mS(); TX_32mS(Mando, n);` | `RF_TX_Send(Mando, 32000, n);` |
| `Sync_48mS(); TX_48mS(Mando, n);` | `RF_TX_Send(Mando, 48000, n);` |
| `Sync_64mS(); TX_64mS(Mando, n);` | `RF_TX_Send(Mando, 64000, n);` |
| `TX_32mS(Mando, n);` (sin SYNC inicial) | `RF_TX_Send(Mando, 32000, n);` |
| `Send_TX(Mando);` | `RF_TX_Send(Mando, 49000, 4);` |

Diferencias a tener en cuenta:
- `RF_TX_Send()` ya incluye el SYNC inicial: no hay que llamar a `Sync_xxmS()`.
- Las funciones antiguas emiten tramas un ~2 % más cortas que su nombre (`TX_32mS` mide 31,4 ms, `TX_64mS` 62,8 ms). `RF_TX_Send()` da la duración pedida. Si un receptor estuviera ajustado justo al límite, comprobarlo.
- `Send_TX()` emitía 4 tramas de ~49 ms sin SYNC inicial.

Cuando un proyecto ya no use las funciones antiguas, definir `RF_TX_NO_LEGACY` antes de incluir la librería:
```c
#define RF_TX_NO_LEGACY
#include "rf_library/rf_tx.c"
```
Desaparece el aviso y, si queda alguna llamada antigua, el compilador da error (`Undefined identifier`) en esa línea.
