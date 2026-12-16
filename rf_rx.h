/* =============================================================================
 *                         LIBERIA DE RECECPCION RF
 * 
 * Autor: Martin Andersen
 * Compania: IDEAA Lab ( http://www.ideaalab.com )
 * 
 * ========================================================================== */

#ifndef RF_RX_H
#define	RF_RX_H

#include "rf_remotes.h"

/* COMPROBACIONES DE COMPATIBILIDAD */
#ifdef RF_TIMER0
	#error "Cambiar RF_TIMER0 por RF_RX_TIMER0"
#endif
#ifdef RX_TIMER0
	#error "Cambiar RX_TIMER0 por RF_RX_TIMER0"
#endif
#ifdef RF_COUNT_TIME
	#error "Cambiar RF_COUNT_TIME por RF_RX_COUNT_TIME"
#endif
#ifdef RF_RX_COUNT_TIME
	#warning "Ya no es necesario declarar esto. El tiempo siempre se cuenta"
#endif
#ifdef RF_MANTENIDO
	#warning "Ya no es necesario declarar esto. RFmantenido siempre esta activo"
#endif

#bit INTEDG = getenv("bit:INTEDG")

//definir prioridad de interrupciones
#ifdef RF_RX_TIMER0
	#priority timer0,ext
#else
	#priority timer1,ext
#endif

#ifndef RF_MANTENIDO_TIME_OUT
#define RF_MANTENIDO_TIME_OUT	200	//mS
#endif

/* CONSTANTS */
#define FALLING		0	//falling edge
#define RISING		1	//rising edge

#ifndef RF_TRAMA_MINIMA
#define RF_TRAMA_MINIMA	16	//duracion de la trama mas corta que podemos recibir (en mS)
#endif

#define RF_MIN_PULSE	(RF_TRAMA_MINIMA * 1000 / 128)//300	//minimum duration allowed for received pulse, in uS (theoreticaly is 16*ALFA)
#define RF_BUFFER_SIZE	24	//length of the data stream received
#define RF_MANTENIDO_TIME_OUT_US	(RF_MANTENIDO_TIME_OUT * 1000)	//tiempo en uS para que se considere que se ha dejado de pulsar el boton

/*
 * TIEMPOS A 24 Y 48 MHz
 * A 24 y 48 MHz el timer va a 1,5 MHz: 1 tick = 2/3 us (hasta diciembre de 2026
 * la conversion multiplicaba por 3/2 y todos los tiempos salian 2,25 veces mas
 * largos). En el resto de frecuencias (4, 8, 16, 32 MHz) 1 tick = 1 us y lo que
 * sigue no cambia nada.
 *
 * Hay dos modos:
 * - Ticks (por defecto desde diciembre de 2026): la libreria mide y acumula en
 *   ticks y los umbrales (RF_MIN_PULSE y RF_MANTENIDO_TIME_OUT) se pasan a ticks
 *   al compilar: no hay ninguna conversion en tiempo de ejecucion y no se compila
 *   RfTicksDiv3() (235 palabras de ROM menos en el MuRF, un PIC16F1455). Las
 *   comparaciones dan lo mismo que en el modo exacto (como mucho, 1 tick de
 *   diferencia).
 *   GetRFTime() sigue devolviendo us: convierte al leer, y la conversion solo
 *   ocupa ROM si el proyecto la llama. Las variables globales de duracion
 *   (HighPulseDuration, TotalPulseDuration, LastFrameDuration,
 *   TotalFrameDuration, TimeSinceLastValidFrame) estan en ticks: para leerlas
 *   en us, RF_UNITS_TO_US().
 * - Exacto: definir RF_RX_US antes de incluir rf_rx.c. Cada pulso se pasa a us
 *   al medirlo, con RfTicksDiv3(), y todas las variables de duracion estan en
 *   us (como hasta diciembre de 2026). Solo hace falta si el proyecto lee esas
 *   variables directamente esperando us.
 * RF_RX_TICKS (el define del modo ticks cuando no era el de por defecto) se sigue
 * aceptando y no cambia nada.
 *
 * "Unidades" son las de la libreria: ticks por defecto y us con RF_RX_US.
 *   RF_TICKS_TO_US(t)		ticks a us exactos, en tiempo de ejecucion
 *   RF_US_TO_TICKS(us)		us a ticks (x 3/2), para constantes (al compilar)
 *   RF_UNITS_TO_US(x)		unidades a us (en el modo exacto no hace nada)
 *   RF_US_TO_UNITS(us)		us a unidades, para constantes (al compilar)
 *   RF_TICKS_TO_UNITS(t)	ticks del timer a unidades (uso interno)
 */
#if getenv("CLOCK") == 24000000 || getenv("CLOCK") == 48000000
    // Convert ticks (0.666us) to real uS: t_us = t_ticks * 2 / 3 = t - t / 3.
    // t / 3 con desplazamientos y sumas (Hacker's Delight, divu3): exacto y sin
    // la division de 32 bits por software (~70 us en un PIC16), que se ejecuta en
    // cada vuelta de DataReady() y hacia perder flancos con tramas cortas.
    // CCS no compila las funciones a las que no se llama: en el modo ticks solo
    // ocupa ROM si el proyecto usa GetRFTime() o RF_TICKS_TO_US().
    int32 RfTicksDiv3(int32 n){
        int32 q;
        int8 r;
        q = (n >> 2) + (n >> 4);
        q = q + (q >> 4);
        q = q + (q >> 8);
        q = q + (q >> 16);
        r = n - (q + q + q);			//resto, de 0 a 5
        return(q + (((int16)r * 11) >> 5));
    }
    #define RF_TICKS_TO_US(x)    ((x) - RfTicksDiv3(x))
    // Truncado: RF_TICKS_TO_US() redondea hacia arriba (t - t/3), asi que con
    // "x > RF_US_TO_TICKS(us)" el resultado es el mismo que en el modo exacto, y
    // con "x < RF_US_TO_TICKS(us)" tambien si us es impar (si no, 1 tick de diferencia).
    #define RF_US_TO_TICKS(x)    (((x) * 3) / 2)
#else
    #define RF_TICKS_TO_US(x)    (x)
    #define RF_US_TO_TICKS(x)    (x)
#endif

#ifdef RF_RX_US
    #ifdef RF_RX_TICKS
        #error "rf_rx: RF_RX_US (modo exacto) y RF_RX_TICKS no pueden ir juntos"
    #endif
    #define RF_TICKS_TO_UNITS(x)	RF_TICKS_TO_US(x)
    #define RF_UNITS_TO_US(x)		(x)
    #define RF_US_TO_UNITS(x)		(x)
#else
    #define RF_TICKS_TO_UNITS(x)	(x)
    #define RF_UNITS_TO_US(x)		RF_TICKS_TO_US(x)
    #define RF_US_TO_UNITS(x)		RF_US_TO_TICKS(x)
#endif

//umbrales en unidades de la libreria (son constantes: no ocupan ROM de mas)
#define RF_MIN_PULSE_UNITS			RF_US_TO_UNITS(RF_MIN_PULSE)
#define RF_MANTENIDO_TIME_OUT_UNITS	RF_US_TO_UNITS(RF_MANTENIDO_TIME_OUT_US)

#ifdef RF_RX_TIMER0
#define TIMER_MAX_VAL		256
#define GET_TIMER_VAL		get_timer0()
#define SET_TIMER_VAL(x)	set_timer0(x)
#else
#define TIMER_MAX_VAL		65536
#define GET_TIMER_VAL		get_timer1();
#define SET_TIMER_VAL(x)	set_timer1(x)
#endif

/* VARIABLES GLOBALES */
int1 flagPulse = FALSE;				//indica si hay un pulso para contabilizar
int1 flagPulseSync = FALSE;			//indica si se recibio el pulso sync
int1 prevRFmantenido = FALSE;		//lo usamos para saber cuando inica o acaba una pulsacion
int1 RFmantenido = FALSE;			//indica si se esta manteniendo el pulsador de un mando a distancia

int8 CountedBits = 0;				//numero de bits contados

//asumimos que un pulso (H+L) no puede ser mayor a 65535
#ifdef RF_RX_TIMER0
int16 Cycles = 0;					//vueltas del timer0
int16 CountedCycles = 0;			//vueltas del timer0 almacenadas para que no cambien en una posible interrupcion
#else
int8 Cycles = 0;					//vueltas del timer1
int8 CountedCycles = 0;				//vueltas del timer1 almacenadas para que no cambien en una posible interrupcion
#endif
// Todas las duraciones (HighPulseDuration, TotalPulseDuration, etc.) se expresan en
// unidades de la libreria: ticks del timer (a 24/48 MHz, 2/3 us), o us reales con RF_RX_US.
// En el resto de frecuencias, 1 tick = 1 us.
int16 HighPulseDuration = 0;		//duracion de la parte alta del pulso, en unidades
int16 TotalPulseDuration = 0;		//duracion del pulso completo (alta + baja)), en unidades

#ifdef RF_RX_TIMER0
int8 TmrVal = 0;
#else
int16 TmrVal = 0;
#endif

int32 LastFrameDuration = 0;		//duracion de la ultima trama recibida, en unidades (en us: GetRFTime())
int32 TotalFrameDuration = 0;		//duracion de todos los pulsos recibidos, en unidades
int32 TimeSinceLastValidFrame = 0;	//tiempo transcurrido desde el ultimo dato valido, en unidades

#ifdef RF_RX_FIFO
//cola de flancos (RF_RX_FIFO): permite que el lazo principal tarde en llamar a DataReady()
#ifndef RF_FIFO_SIZE
#define RF_FIFO_SIZE	16			//flancos (potencia de 2): 3 bytes de RAM cada uno
#endif
#if (RF_FIFO_SIZE & (RF_FIFO_SIZE - 1)) != 0
	#error "RF_FIFO_SIZE tiene que ser potencia de 2"
#endif
int16 RfFifoT[RF_FIFO_SIZE];		//duracion de cada flanco, en ticks
int8 RfFifoE[RF_FIFO_SIZE];			//tipo de flanco (RISING/FALLING)
int8 RfFifoIn = 0;
int8 RfFifoOut = 0;
int8 RfFifoN = 0;
int1 RfFifoOvf = FALSE;
#endif

rfRemote rfBuffer;					//buffer de recepcion
rfRemote rfReceived;				//data received

/* PROTOTIPOS */
void EXT_isr(void);
void RF_timer_isr(void);
void EncenderRF(void);
void ApagarRF(void);
short DataFrameComplete(void);
short CalcTimes(void);
short DataReady(void);
int32 GetRFTime(void);
void RestartRFmantenido(void);
void LimpiarRF(void);
void RF_Resync(void);

#endif	/* RF_RX_H */


